use scinumtools3::{Error, FunctionNode, Project, ValueNodeData};
use std::{cell::Cell, rc::Rc};

#[test]
fn callbacks_receive_nodes_literals_and_environment() {
    let mut project = Project::new().unwrap();
    project
        .add_function_value("calculate", |env, args| {
            assert_eq!(args.len(), 5);
            assert_eq!(args[0].path()?, "scale");
            assert_eq!(
                args[0].metadata("description")?.as_deref(),
                Some("scale parameter")
            );
            assert_eq!(args[0].units()?.as_deref(), Some("cm"));
            assert_eq!(args[2].as_string()?, "μ, quoted \"");
            assert!(args[3].as_bool()?);
            assert!(!args[4].as_bool()?);
            assert_eq!(env.node("scale")?.as_f64()?, 10.0);
            Ok(ValueNodeData::from(args[0].as_f64()? * args[1].as_i64()? as f64).with_units("cm"))
        })
        .unwrap();
    project
        .add_function_value("constant", |_, args| {
            assert!(args.is_empty());
            Ok(42_i64.into())
        })
        .unwrap();
    project.add_source("scale float = 10 cm\n  ?descr \"scale parameter\"\nresult float = calculate({?scale}, 2, \"μ, quoted \\\"\", true, false) m\nconstant int = constant()\n").unwrap();
    project.parse().unwrap();
    assert_eq!(project.node("result").unwrap().as_f64().unwrap(), 0.2);
    assert_eq!(project.node("constant").unwrap().as_i64().unwrap(), 42);
}

#[test]
fn arrays_units_relative_references_and_node_imports() {
    let mut project = Project::new().unwrap();
    project
        .add_function_value("echo", |_, args| ValueNodeData::from_node(&args[0]))
        .unwrap();
    project
        .add_function_nodes("generated", |_, args| {
            Ok(vec![
                FunctionNode::new("matrix", ValueNodeData::from_node(&args[0])?),
                FunctionNode::new("singleton", vec![true]),
                FunctionNode::new("empty", Vec::<f64>::new()),
                FunctionNode::new("names", vec!["α".to_owned(), "".to_owned()]),
                FunctionNode::new("count", u64::MAX),
            ])
        })
        .unwrap();
    project.add_source("group\n  matrix float[2,2] = [[1,2],[3,4]] cm\n  copy float[2,2] = echo({.matrix}) m\nrecords generated({?group.matrix})\n").unwrap();
    project.parse().unwrap();
    assert_eq!(
        project.node("group.copy").unwrap().as_f64_array().unwrap(),
        vec![0.01, 0.02, 0.03, 0.04]
    );
    assert_eq!(
        project.node("records.matrix").unwrap().shape().unwrap(),
        vec![2, 2]
    );
    assert!(project
        .node("records.singleton")
        .unwrap()
        .is_array()
        .unwrap());
    assert_eq!(
        project.node("records.empty").unwrap().value_len().unwrap(),
        0
    );
    assert_eq!(
        project
            .node("records.names")
            .unwrap()
            .as_string_array()
            .unwrap(),
        vec!["α", ""]
    );
    assert_eq!(
        project.node("records.count").unwrap().as_u64().unwrap(),
        u64::MAX
    );
    assert!(!project.node("records.count").unwrap().is_array().unwrap());
}

struct Released(Rc<Cell<usize>>);
impl Drop for Released {
    fn drop(&mut self) {
        self.0.set(self.0.get() + 1);
    }
}

#[test]
fn closures_are_released_once_and_failed_registration_keeps_ownership() {
    let releases = Rc::new(Cell::new(0));
    {
        let mut project = Project::new().unwrap();
        for expected in [0, 1] {
            let guard = Released(releases.clone());
            let outcome = project.add_function_value("same", move |_, _| {
                let _ = &guard;
                Ok(1_i64.into())
            });
            assert_eq!(outcome.is_err(), expected == 1);
            assert_eq!(releases.get(), expected);
        }
        project.add_source("value int = same()\n").unwrap();
        project.parse().unwrap();
        assert_eq!(releases.get(), 1);
        assert!(project
            .add_function_value("late", |_, _| Ok(true.into()))
            .is_err());
    }
    assert_eq!(releases.get(), 2);
}

#[test]
fn callback_errors_panics_and_result_validation_become_parse_errors() {
    for scenario in 0..4 {
        let mut project = Project::new().unwrap();
        project
            .add_function_value("fail", move |_, _| match scenario {
                0 => Err(Error("deliberate error".into())),
                1 => panic!("deliberate panic"),
                2 => Ok(ValueNodeData::from(vec![1.0, 2.0]).with_shape(vec![3])),
                _ => Ok(ValueNodeData::from("invalid\0string")),
            })
            .unwrap();
        project.add_source("value float = fail()\n").unwrap();
        let message = project.parse().unwrap_err().to_string();
        assert!(
            message.contains(match scenario {
                0 => "deliberate error",
                1 => "deliberate panic",
                2 => "shape",
                _ => "NUL",
            }),
            "{message}"
        );
    }
}

#[test]
fn overriding_a_function_skips_it_and_none_references_are_readable() {
    let mut project = Project::new().unwrap();
    project
        .add_function_value("unreachable", |_, _| panic!("overridden function ran"))
        .unwrap();
    project
        .add_function_value("inspect", |_, args| {
            assert!(!args[0].has_value()?);
            assert!(args[0].is_array()?);
            Ok(true.into())
        })
        .unwrap();
    project.add_source("absent float[2,3] = none\nvalue int = unreachable()\nchecked bool = inspect({?absent})\n").unwrap();
    project.add_override("value = 7").unwrap();
    project.parse().unwrap();
    assert_eq!(project.node("value").unwrap().as_i64().unwrap(), 7);
    assert!(project.node("checked").unwrap().as_bool().unwrap());
}
