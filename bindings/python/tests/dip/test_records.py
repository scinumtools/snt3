from scinumtools3.dip import DIP, RecordFilter, RecordFormat, RecordQuery, records, records_text


def test_records_filter_fields_pagination_and_missing_values():
    parser = DIP()
    parser.add_string(
        'findings[first]\n'
        '  category str = "warning"\n'
        '  quote str = "first quote"\n'
        'findings[second]\n'
        '  category str = "numerical"\n'
        '  quote str = "second quote"\n'
        'findings[third]\n'
        '  category str = "warning"\n'
    )
    env = parser.parse()

    query = RecordQuery(
        "findings",
        filters=[RecordFilter("category", "warning")],
        fields=["quote", "missing"],
        limit=1,
    )
    result = records(env, query)
    assert result.total == 2
    assert len(result) == 1
    assert result.items[0].id == "first"
    assert result.items[0].path == "findings[first]"
    assert result.items[0].fields[0].present
    assert result.items[0].fields[0].description.value_text == '"first quote"'
    assert not result.items[0].fields[1].present

    query.offset = 1
    next_result = records(env, query)
    assert [item.id for item in next_result] == ["third"]
    assert not next_result.items[0].fields[0].present

    query.add_filter(RecordFilter("missing", "anything"))
    assert records(env, query).total == 0


def test_records_text_escapes_tsv_and_preserves_nul_cells():
    parser = DIP()
    parser.add_string(
        'rows[]\n'
        '  text str = "space tab\\tline\\nslash\\\\end\\r"\n'
        '  count int = 3\n'
        'rows[]\n'
        '  text str = ""\n'
        '  count int = 4\n'
        'rows[]\n'
        '  text str = none\n'
        '  count int = 5\n'
    )
    env = parser.parse()
    query = RecordQuery("rows", fields=["text", "count"], limit=None)

    tsv = "space tab\\tline\\nslash\\\\end\\r\t3\n\t4\n\t5\n"
    assert records_text(env, query) == tsv
    assert records_text(env, query, RecordFormat.Tsv, header=True) == "text\tcount\n" + tsv
    assert records_text(env, query, RecordFormat.Nul) == (
        "space tab\tline\nslash\\end\r\0" "3\0" "\0" "4\0" "\0" "5\0"
    )
