use scinumtools3 as snt;
use snt::{
    dip::{Environment, ValueNode, DIP},
    mat::{Element, Material, MatterSpec, Norm, Substance},
    puq::{catalog, Catalog, Quantity},
};

#[test]
fn independent_quantities_and_materials_work_on_parallel_threads() {
    let workers: Vec<_> = (0..8)
        .map(|_| {
            std::thread::spawn(|| {
                for _ in 0..64 {
                    let length = Quantity::new("3.048*m").unwrap();
                    let feet = length.convert("US_ft").unwrap();
                    assert_eq!(feet.to_string().unwrap(), "10*ft");
                    let water = Substance::new("H2O").unwrap();
                    let mass = water.get_component_mass().unwrap();
                    assert!(
                        (mass.convert("u").unwrap().get_value().unwrap() - 18.015286).abs() < 1e-5
                    );
                }
            })
        })
        .collect();
    for worker in workers {
        worker.join().unwrap();
    }
}

#[test]
fn native_mat_functions_are_explicitly_loaded() {
    let mut parser = DIP::new().unwrap();
    parser.load_functions("materials").unwrap();
    parser.load_functions("materials").unwrap();
    parser
        .add_string(
            "formula str = \"H2O\"\n\
             mass float = mat_substance_component_mass({?formula}) u\n\
             water mat_substance({?formula})\n",
        )
        .unwrap();
    let env = parser.parse().unwrap();
    let mass = env.cursor("mass").unwrap().as_value::<f64>().unwrap();
    assert!((mass - 18.015286).abs() < 1e-5);
    assert_eq!(
        env.cursor("water.electrons")
            .unwrap()
            .as_value::<f64>()
            .unwrap(),
        10.0
    );
}

#[test]
fn optional_function_collections_are_absent_by_default() {
    let mut parser = DIP::new().unwrap();
    assert!(parser.load_functions("missing").is_err());
    parser.add_string("water mat_substance(\"H2O\")\n").unwrap();
    assert!(parser.parse().is_err());
}

#[test]
fn hdf5_collection_loads_through_the_native_adapter() {
    let mut parser = DIP::new().unwrap();
    parser.load_functions("hdf5").unwrap();
    parser.load_functions("hdf5").unwrap();
    parser
        .add_string("value float = (hdf5_dataset(\"missing-snt-function-test.h5\", \"/value\"))\n")
        .unwrap();
    let error = parser
        .parse()
        .err()
        .expect("missing file must fail")
        .to_string();
    assert!(error.contains("Cannot read HDF5 function value"), "{error}");
}

#[test]
fn familiar_quantity_and_material_objects_share_native_quantities() {
    let length = Quantity::new("3.048*m").unwrap();
    let feet = length.convert("US_ft").unwrap();
    assert!((feet.get_value().unwrap() - 10.0).abs() < 1e-12);
    assert_eq!(feet.to_string().unwrap(), "10*ft");
    assert_eq!(length.get_value().unwrap(), 3.048);
    assert!(length.convert("kg").is_err());
    assert!(Quantity::new("bad_unit_for_test").is_err());

    assert_eq!(Quantity::new("10(2)*m").unwrap().uncertainty().unwrap(), Some(2.0));
    assert_eq!(Quantity::new("10*m").unwrap().uncertainty().unwrap(), None);
    let prefixes = catalog(Catalog::Prefixes, true).unwrap();
    assert!(prefixes.starts_with('{'));
    assert!(prefixes.contains("kilo"));
    assert!(Catalog::BaseUnits.text(false).unwrap().contains("meter"));

    let carbon = Element::new("C{13}").unwrap();
    assert_eq!(carbon.protons().unwrap(), 6.0);
    assert_eq!(carbon.electrons().unwrap(), 6.0);
    assert!(
        carbon
            .get_component_mass()
            .unwrap()
            .convert("u")
            .unwrap()
            .get_value()
            .unwrap()
            > 13.0
    );
    let water = Substance::new("H2O").unwrap();
    let mass = water.get_component_mass().unwrap();
    drop(water); // The quantity is an independent owned native result.
    assert!((mass.convert("u").unwrap().get_value().unwrap() - 18.015286).abs() < 1e-5);
}

#[test]
fn typed_matter_constraints_and_incremental_compositions_use_cpp_semantics() {
    let mut water = Substance::new("H2O").unwrap();
    assert!(water.get_mass().unwrap().is_none());
    water
        .set_matter(&MatterSpec {
            mass_density: Some(Quantity::new("1000*kg/m3").unwrap()),
            volume: Some(Quantity::new("1*L").unwrap()),
            ..Default::default()
        })
        .unwrap();
    assert!(
        (water
            .get_mass()
            .unwrap()
            .unwrap()
            .convert("kg")
            .unwrap()
            .get_value()
            .unwrap()
            - 1.0)
            .abs()
            < 1e-12
    );
    assert!(water
        .set_matter(&MatterSpec {
            mass_density: Some(Quantity::new("1*kg/m3").unwrap()),
            volume: Some(Quantity::new("1*m3").unwrap()),
            mass: Some(Quantity::new("2*kg").unwrap()),
            ..Default::default()
        })
        .is_err());
    // Failed updates preserve the previous native object state.
    assert!(
        (water
            .get_mass()
            .unwrap()
            .unwrap()
            .convert("kg")
            .unwrap()
            .get_value()
            .unwrap()
            - 1.0)
            .abs()
            < 1e-12
    );

    let mut formula = Substance::new("H2").unwrap();
    formula.add("O", 1).unwrap();
    assert!(
        (formula
            .get_component_mass()
            .unwrap()
            .convert("u")
            .unwrap()
            .get_value()
            .unwrap()
            - 18.015286)
            .abs()
            < 1e-5
    );
    let mut material = Material::with_norm("0.965 <H2O> 0.035 <NaCl>", Norm::MassFraction).unwrap();
    let before = material
        .get_composite_mass()
        .unwrap()
        .convert("u")
        .unwrap()
        .get_value()
        .unwrap();
    material.add("NaCl", 0.1).unwrap();
    assert!(
        material
            .get_composite_mass()
            .unwrap()
            .convert("u")
            .unwrap()
            .get_value()
            .unwrap()
            > before
    );
}

#[test]
fn dip_parser_returns_a_separate_environment_with_cursors_and_value_nodes() {
    let mut parser = DIP::new().unwrap();
    parser
        .add_string("distance float = 3 m\nsteps int = 7\n")
        .unwrap();
    parser
        .add_function_value("twice", |_, args| Ok((args[0].as_i64()? * 2).into()))
        .unwrap();
    parser.add_string("result int = twice({?steps})\n").unwrap();
    parser.add_override_string("steps = 9").unwrap();
    let env: Environment = parser.parse().unwrap();
    assert_eq!(env.cursor("result").unwrap().as_value::<i64>().unwrap(), 18);
    let node: ValueNode<'_> = env.get_node("distance").unwrap();
    assert_eq!(node.as_f64().unwrap(), 3.0);
    assert_eq!(node.get_units().unwrap().unwrap().to_string().unwrap(), "m");
    assert_eq!(
        env.cursor("distance")
            .unwrap()
            .get_node()
            .unwrap()
            .path()
            .unwrap(),
        "distance"
    );
    assert!(env.cursor("absent").is_err());
    assert!(env.get_node("").is_err());
}

#[test]
fn named_source_registration_retains_its_cpp_meaning() {
    let dir = std::env::temp_dir().join(format!("snt-namespaced-{}", std::process::id()));
    std::fs::create_dir_all(&dir).unwrap();
    let source = dir.join("source μ.dipl");
    std::fs::write(&source, "value int = 42\n").unwrap();
    let mut parser = DIP::new().unwrap();
    parser.add_source("external", &source).unwrap();
    parser
        .add_string("answer int = {external?value}\n")
        .unwrap();
    assert_eq!(
        parser
            .parse()
            .unwrap()
            .get_node("answer")
            .unwrap()
            .as_i64()
            .unwrap(),
        42
    );
    std::fs::remove_dir_all(dir).unwrap();
}
