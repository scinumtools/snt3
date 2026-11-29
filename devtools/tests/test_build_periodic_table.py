"""Offline tests of NIST's uncertainty and energy-classification conventions."""
import csv
import importlib.util
import io
from pathlib import Path
import unittest

spec = importlib.util.spec_from_file_location("periodic_import", Path(__file__).parents[1] / "build_periodic_table.py")
importer = importlib.util.module_from_spec(spec)
spec.loader.exec_module(importer)


class NistImporterTests(unittest.TestCase):
    def test_parenthesized_uncertainties_are_absolute(self):
        value, uncertainty, estimated = importer.nist_number("1.007 825 032 23(9)")
        self.assertEqual(value, 1.00782503223)
        self.assertEqual(uncertainty, 9e-11)
        self.assertFalse(estimated)
        self.assertEqual(importer.nist_number("0.999 885(70)"), (0.999885, 0.00007, False))
        self.assertEqual(importer.nist_number("294.21392(71#)"), (294.21392, 0.00071, True))

    def test_unknown_uncertainty_is_not_zero(self):
        self.assertEqual(importer.nist_number("12"), (12.0, None, False))
        self.assertEqual(importer.nist_number(" "), (None, None, False))
        with self.assertRaises(ValueError):
            importer.nist_number("unrecognized value")

    def csv_sample(self):
        output = io.StringIO()
        writer = csv.writer(output)
        writer.writerow(["At. num", "Sp. Name", "Ion Charge", "Prefix", "Ionization Energy (a) (eV)",
                         "Suffix", "Uncertainty (b) (eV)", "References"])
        # NIST CSV spreadsheet wrappers, parentheses, brackets, blanks and trailing zeros.
        for row in [[1, "H I", 0, "(", "13.598434599702", ")", "0.000000000012", "HDEL"],
                    [2, "He I", 0, "", "24.587389011", "", "0.000000025", "L17714"],
                    [3, "Li I", 0, "[", "5.3900", "]", "", "ref"],
                    [110, "Ds CVIII", 107, "", "", "", "", ""]]:
            writer.writerow([f'="{value}"' for value in row])
        return output.getvalue()

    def test_asd_classification_unknowns_and_significant_digits(self):
        rows = importer.parse_ionization(self.csv_sample())
        self.assertEqual(rows[0][2:5], (13.598434599702, 1.2e-11, "THEORETICAL"))
        self.assertEqual(rows[1][4], "EVALUATED")
        self.assertEqual(rows[2][3:5], (None, "SEMIEMPIRICAL"))
        self.assertEqual(rows[2][6], "5.3900")
        self.assertEqual(rows[3][2:5], (None, None, "UNKNOWN"))

    def test_changed_asd_schema_is_rejected(self):
        with self.assertRaises(ValueError):
            importer.parse_ionization("error page returned instead of CSV")


if __name__ == "__main__":
    unittest.main()
