import pytest
import numpy as np

from scinumtools3.puq import Quantity
from scinumtools3.dip import DIP, Environment, ValueNode, Cursor, PathKind


def test_cursor_none_value():
    dip = DIP()
    dip.add_string('optional int = none')
    env = dip.parse()
    assert env['optional'].value is None


def test_link_node_is_inspectable_and_value_access_is_safe():
    dip = DIP()
    dip.add_string('catalog map')
    dip.add_string('catalog[source]')
    dip.add_string('  value str = "shared"')
    dip.add_string('aliases map')
    dip.add_string('aliases[item] link = {?catalog[source]}')
    env = dip.parse()

    link = env['aliases[item]']
    assert link.node_type == 'link'
    assert link.link_source == ''
    assert link.link_target == 'catalog[source]'
    assert link.value is None
    assert link.to_numpy() is None
    assert link['value'].value == 'shared'
    assert link['value'].node_type == 'string'
    assert env['catalog'].node_type == 'map'
    assert env['catalog'].link_target is None

    node = next(node for node in env.nodes if node.name == 'aliases[item]')
    assert node.node_type == 'link'
    assert node.link_target == 'catalog[source]'
    assert node.value is None
    assert node.dtype is not None
    assert node.shape == []
    assert node.to_numpy() is None


def test_cursor_children():
    dip = DIP()
    dip.add_string(
        'settings\n'
        '  count int = 2\n'
        '  nested.value int = 3\n'
        'model.inner.value int = 4\n'
        'materials[copper]\n'
        '  density int = 5\n'
        'samples[]\n'
        '  mass int = 6\n'
    )
    env = dip.parse()

    root = env[''].children()
    assert set(root) == {'settings', 'model', 'materials', 'samples'}
    assert root['settings'].children()['count'].value == 2
    assert root['settings']['nested']['value'].value == 3
    assert root['model']['inner']['value'].value == 4
    assert dict(root['materials'].items())['copper'].children()['density'].value == 5
    assert root['samples'].elements()[0]['mass'].value == 6
    assert root['settings'].children()['count'].children() == {}
    with pytest.raises(RuntimeError, match='Wrong collection kind'):
        root['materials'].children()


def test_cursor_entries_cover_groups_maps_and_lists():
    dip = DIP()
    dip.add_string(
        'settings\n'
        '  zeta int = 2\n'
        '  alpha int = 3\n'
        'materials[gold]\n'
        '  density int = 4\n'
        'materials[silver]\n'
        '  density int = 5\n'
        'samples[]\n'
        '  mass int = 6\n'
        'samples[]\n'
        '  mass int = 7\n'
    )
    env = dip.parse()

    assert [entry.name for entry in env[''].entries()] == ['settings', 'materials', 'samples']
    assert env[''].entry_names() == ['settings', 'materials', 'samples']
    assert [entry.name for entry in env['settings'].entries()] == ['zeta', 'alpha']
    assert [entry.name for entry in env['materials'].entries()] == ['gold', 'silver']
    assert env['materials'].entry_names() == ['gold', 'silver']
    assert env['materials'].entries()[1].cursor['density'].value == 5
    assert [entry.index for entry in env['samples'].entries()] == [0, 1]
    assert [entry.indices for entry in env['samples'].entries()] == [[0], [1]]
    assert env['samples'].entry_names() == ['0', '1']
    assert all(entry.name == '' for entry in env['samples'].entries())
    assert env['samples'].entries()[1].cursor['mass'].value == 7
    assert env['settings']['zeta'].entries() == []
    assert env['settings']['zeta'].entry_names() == []


def test_cursor_print():
    
    # prepare node collections
    dip = DIP()
    dip.add_string(
        "foo\n"
        "  jerk[]\n"
        "    snap[crackle]\n"
        "      pop int = 3\n"
    )
    env = dip.parse()

    # group collection
    cur = env["foo"];
    assert repr(cur) == "Cursor('foo')" 
    assert str(cur) == "Cursor('foo')"

    # list collection
    cur = env["foo.jerk"].elements();
    assert repr(cur) == "[Cursor('foo.jerk[0]')]"
    assert str(cur) == "[Cursor('foo.jerk[0]')]"

    # map collection
    cur = env["foo.jerk[0].snap"].items();
    assert repr(cur) == "[('crackle', Cursor('foo.jerk[0].snap[crackle]'))]"
    assert str(cur) == "[('crackle', Cursor('foo.jerk[0].snap[crackle]'))]"

    # group collection with a value
    cur = env["foo.jerk[0].snap[crackle].pop"];
    assert repr(cur) == "Cursor('foo.jerk[0].snap[crackle].pop', 3)"
    assert str(cur) == "Cursor('foo.jerk[0].snap[crackle].pop', 3)"
    
def test_cursor_traverse():

    # prepare node collections
    dip = DIP()
    dip.add_string((
        "jerk.snap[crackle]\n"
        "  bar str = \"pot\"\n"
        "  pop[]\n"
        "    foo bool = true\n"
        "  pop[]\n"
        "    foo int = 3\n"
        "  pop[]\n"
        "    foo float = 4e5\n"
        "jerk.snap[lock]\n"
        "  bar str = \"shot\"\n"
        "jerk.baz bool = false\n"
    ))
    env = dip.parse()

    assert env["jerk.baz"].kind == PathKind.Group
    assert env["jerk.snap"].kind == PathKind.Map
    assert env["jerk.snap[crackle].pop"].kind == PathKind.List
    
    # save parsed list names
    params_parsed = []
    group = env["jerk.baz"];
    params_parsed.append(group.to_string());
    for key, item in env["jerk.snap"].items():
        params_parsed.append(item.to_string());
        group = item["bar"];
        if key == "crackle":
            for item in item["pop"].elements():
                params_parsed.append(item.to_string());
                group = item["foo"];
                params_parsed.append(group.to_string());
        elif key == "lock":
            group = item["bar"];
            params_parsed.append(group.to_string());

    # set a reference list
    params_ref = [
        "Cursor('jerk.baz', false)",
        "Cursor('jerk.snap[crackle]')",
        "Cursor('jerk.snap[crackle].pop[0]')",
        "Cursor('jerk.snap[crackle].pop[0].foo', true)",
        "Cursor('jerk.snap[crackle].pop[1]')",
        "Cursor('jerk.snap[crackle].pop[1].foo', 3)",
        "Cursor('jerk.snap[crackle].pop[2]')",
        "Cursor('jerk.snap[crackle].pop[2].foo', 4e5)",
        "Cursor('jerk.snap[lock]')",
        "Cursor('jerk.snap[lock].bar', \"shot\")",
    ]

    # compare values
    assert sorted(params_parsed) == params_ref

    # test if key exists in a map
    assert ('crackle' in env['jerk.snap'])
    assert ('flock' not in env['jerk.snap'])
    assert env['jerk.snap'].has_item('crackle')
    
def test_cursor_values():

    # prepare node collections
    dip = DIP()
    dip.add_string((
        "jerk.snap[crackle]\n"
        "  bar str = \"pot\"\n"
        "  pop[]\n"
        "    foo bool[3] = [true,false,true]\n"
        "  pop[]\n"
        "    foo int[2,3] = [[1,2,3],[4,5,6]]\n"
        "  pop[]\n"
        "    foo uint32 = 2993\n"
        "  pop[]\n"
        "    foo float = 4e5\n"
        "jerk.snap[lock]\n"
        "  bar str = \"shot\"\n"
        "jerk.baz bool = false\n"
    ))
    env = dip.parse()

    group = env["jerk.baz"]
    assert type(group.value) == bool
    assert group.value == False
    vnumpy = group.to_numpy()
    assert type(vnumpy) == np.ndarray
    np.testing.assert_array_equal(vnumpy, np.array(False))
    
    group = env["jerk.snap[crackle].pop[0].foo"]
    assert group.shape == [3]
    assert type(group.value) == list
    assert group.value == [True,False,True]
    vnumpy = group.to_numpy()
    assert type(vnumpy) == np.ndarray
    np.testing.assert_array_equal(vnumpy, np.array([True,False,True]))
    
    group = env["jerk.snap[crackle].pop[1].foo"]
    assert group.shape == [2,3]
    assert type(group.value) == list
    assert group.value == [[1,2,3],[4,5,6]]
    vnumpy = group.to_numpy()
    assert type(vnumpy) == np.ndarray
    np.testing.assert_array_equal(vnumpy, np.array([[1, 2, 3], [4, 5, 6]]))
    assert vnumpy.shape == (2,3)
    
    group = env["jerk.snap[crackle].pop[2].foo"]
    assert type(group.value) == int
    assert group.value == 2993
    np.testing.assert_array_equal(group.to_numpy(), np.array(2993, dtype=np.uint64))
    
    group = env["jerk.snap[crackle].pop[3].foo"]
    assert group.shape == [1]
    assert type(group.value) == float
    assert group.value == 4e5
    vnumpy = group.to_numpy()
    assert type(vnumpy) == np.ndarray
    np.testing.assert_array_equal(vnumpy, np.array(4e5))

    group = env["jerk.snap[lock].bar"]
    assert group.shape == [1]
    assert type(group.value) == str
    assert group.value == "shot"
    vnumpy = group.to_numpy()
    assert type(vnumpy) == np.ndarray
    np.testing.assert_array_equal(vnumpy, np.array(["shot"]))
    
def test_cursor_units():

    # prepare node collections
    dip = DIP()
    dip.add_string((
        "foo\n"
        "  bar int = 3 cm\n"
        "  baz float = 39.2"
    ))
    env = dip.parse()

    assert env["foo.bar"].units == Quantity("cm")
    assert env["foo.baz"].units == None



def test_shaped_collection_coordinates_and_empty_grid():
    parser = DIP()
    parser.add_string(
        "labels map[1:2]\nlabels[00]\n  value int = 7\n"
        "grid list[1,2]\ngrid[00,01]\n  value int = 2\n"
        "grid[00,00]\n  value int = 1\nempty list[2,0,3]\n"
    )
    env = parser.parse()
    entries = env["grid"].entries()
    assert [entry.indices for entry in entries] == [[0, 0], [0, 1]]
    assert [entry.index for entry in entries] == [None, None]
    assert env["grid"].entry_names() == ["0,0", "0,1"]
    assert env["grid[00,01].value"].value == 2
    assert env["labels[00].value"].value == 7
    assert env["empty"].entries() == []
