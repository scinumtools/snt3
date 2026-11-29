use scinumtools3::{mat, mat::MatterInput};

#[test]
fn evaluate_element_substance_and_material() {
    let element = mat::element("C{13+2}").unwrap().json().unwrap();
    assert!(element.contains("\"kind\":\"element\""));
    assert!(element.contains("\"charge\":2"));
    assert!(element.contains("\"electrons\":4"));

    let substance = mat::substance("H2O").unwrap().json().unwrap();
    assert!(substance.contains("\"kind\":\"substance\""));
    assert!(substance.contains("\"formula\":\"H2O\""));

    let matter = MatterInput {
        mass_density: Some("1.02*g/cm3".into()),
        volume: Some("1*L".into()),
        ..Default::default()
    };
    let material = mat::material_with(
        "0.965 <H2O> 0.035 <NaCl>",
        "mass_fraction",
        true,
        &matter,
    )
    .unwrap()
    .json()
    .unwrap();
    assert!(material.contains("\"kind\":\"material\""));
    assert!(material.contains("\"normalization\":\"mass_fraction\""));
    assert!(material.contains("\"mass\":{\"value\":1020"));
}

#[test]
fn invalid_input_returns_an_error() {
    assert!(mat::substance("H2O)").is_err());
}
