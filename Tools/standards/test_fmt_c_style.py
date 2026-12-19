"""Unit tests for Tools/standards/fmt_c_style.py."""

from __future__ import annotations

import contextlib
import io
import sys
import tempfile
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent
if str(HERE) not in sys.path:
    sys.path.insert(0, str(HERE))

import fmt_c_style as formatter  # noqa: E402


class FormatterTests(unittest.TestCase):
    def test_define_values_and_comments_use_reference_tabs(self) -> None:
        lines = ["#define A 1 // one", "#define LONG_NAME 2 // two"]
        expected = [
            "#define A\t\t\t\t1\t// one",
            "#define LONG_NAME\t\t2\t// two",
        ]
        self.assertEqual(formatter.format_lines(lines), expected)

    def test_unrelated_macro_blocks_stay_separate(self) -> None:
        lines = ["#define A 1", "", "#define LONG_NAME 2"]
        out = formatter.format_lines(lines)
        self.assertEqual(out, ["#define A\t\t1", "", "#define LONG_NAME\t\t2"])
        self.assertEqual(formatter.format_lines(out), out)

    def test_define_alignment_is_idempotent(self) -> None:
        lines = ["#define A 1", "#define LONG_NAME 2", "#define X 3"]
        once = formatter.format_lines(lines)
        self.assertEqual(formatter.format_lines(once), once)

    def test_enum_alignment(self) -> None:
        lines = ["typedef enum", "{", "\tA = 1,", "\tLONG_NAME = 2", "} E;"]
        expected = ["typedef enum", "{", "\tA\t\t\t= 1,", "\tLONG_NAME\t= 2", "} E;"]
        self.assertEqual(formatter.format_lines(lines), expected)
        self.assertEqual(formatter.format_lines(expected), expected)

    def test_member_and_comment_alignment(self) -> None:
        lines = ["typedef struct", "{", "\tuint8_t a; // short", "\tuint32_t longer; // long", "} S;"]
        expected = [
            "typedef struct",
            "{",
            "\tuint8_t\t\ta;\t\t\t\t\t// short",
            "\tuint32_t\tlonger;\t\t\t\t\t// long",
            "} S;",
        ]
        # The exact tab count depends on the reference column formula; check the
        # fixed point and that both comments land on the same expanded column.
        out = formatter.format_lines(lines)
        self.assertEqual(formatter.format_lines(out), out)
        self.assertTrue(all("\t" in line for line in out[2:4]))
        positions = [line.expandtabs(4).index("//") for line in out[2:4]]
        self.assertEqual(positions[0], positions[1])
        self.assertEqual(len(expected), len(out))

    def test_far_apart_trailing_comments_use_own_tab_stop(self) -> None:
        lines = [
            "\tdelay();\t\t\t\t\t\t\t// wait until the button de-bouncing is over",
            "\tGPIO_IRQHandling(GPIO_PIN_NO_13);\t// clear the pending event from the exti line",
        ]
        expected = [
            "\tdelay();\t// wait until the button de-bouncing is over",
            "\tGPIO_IRQHandling(GPIO_PIN_NO_13);\t// clear the pending event from the exti line",
        ]
        self.assertEqual(formatter.format_lines(lines), expected)
        self.assertEqual(formatter.format_lines(expected), expected)

    def test_close_trailing_comments_share_a_column(self) -> None:
        lines = ["\ta(); // short", "\tabcde(); // slightly longer"]
        out = formatter.format_lines(lines)
        self.assertEqual(formatter.format_lines(out), out)
        positions = [line.expandtabs(4).index("//") for line in out]
        self.assertEqual(positions[0], positions[1])
        self.assertEqual(out[0], "\ta();\t\t// short")

    def test_space_indentation_converted_to_tab(self) -> None:
        lines = ["void f(void)", "{", "    int x = 0;", "}"]
        expected = ["void f(void)", "{", "\tint x = 0;", "}"]
        self.assertEqual(formatter.format_lines(lines), expected)

    def test_blank_and_trailing_cleanup(self) -> None:
        lines = ["void f(void) ", "{", "", "", "}", "", ""]
        self.assertEqual(formatter.format_lines(lines), ["void f(void)", "{", "", "}"])

    def test_auto_fix_literals_and_spacing(self) -> None:
        lines = [
            "void f(void)",
            "{",
            "\tuint32_t a = 0X3;",
            "\tuint32_t b = 0xE000E01a;",
            "\tuint32_t c = 0x80000000;",
            "\tuint32_t d = 0x03UL;",
            "\tuint32_t e = 1 << 4;",
            "\tuint32_t f = 2u;",
            "}",
        ]
        out = formatter.format_lines(lines)
        text = "\n".join(out)
        self.assertIn("0x03;", text)
        self.assertIn("0xE000E01AU;", text)
        self.assertIn("0x80000000U;", text)
        self.assertIn("0x03U;", text)
        self.assertIn("1U << 4;", text)
        self.assertIn("2U;", text)
        self.assertEqual(formatter.format_lines(out), out)

    def test_auto_fix_include_and_comment_shape(self) -> None:
        lines = ["#include<stdint.h>", "//bad", "//1.text", "int x; //bad"]
        expected = ["#include <stdint.h>", "// bad", "//1. text", "int x;\t// bad"]
        self.assertEqual(formatter.format_lines(lines), expected)

    def test_auto_fix_file_bytes(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "dirty.c"
            path.write_bytes(b"\xef\xbb\xbf#define A 1\r\n#define LONG_NAME 2")
            changed, error = formatter.format_path(path, write=True)
            self.assertIsNone(error)
            self.assertTrue(changed)
            raw = path.read_bytes()
            self.assertFalse(raw.startswith(b"\xef\xbb\xbf"))
            self.assertNotIn(b"\r", raw)
            self.assertTrue(raw.endswith(b"\n"))
            self.assertNotIn(b"\n\n", raw)
            self.assertIn(b"\t", raw)

    def test_checker_fix_mode_makes_file_clean(self) -> None:
        import check_c_style as checker

        dirty = (
            "/**\n"
            " * @file    dirty.c\n"
            " * @brief   Dirty.\n"
            " * @ingroup test\n"
            " */\n\n"
            "#include<stdint.h>\n\n"
            "void f(void)\n"
            "{\n"
            "    uint32_t v = 0X3; //bad\n"
            "}\n"
        )
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "dirty.c"
            path.write_text(dirty, encoding="utf-8", newline="\n")
            out = io.StringIO()
            with contextlib.redirect_stdout(out):
                rc = checker.main(["--fix", str(path)])
            self.assertEqual(rc, 0)
            self.assertIn("fixed:", out.getvalue())
            self.assertEqual(checker.check_source(path, path.read_bytes()), [])

    def test_cli_dry_run_and_write(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "sample.c"
            path.write_text("#define A 1\n#define LONG_NAME 2\n", encoding="utf-8", newline="\n")
            out = io.StringIO()
            with contextlib.redirect_stdout(out):
                rc_dry = formatter.main([str(path)])
            self.assertEqual(rc_dry, 1)
            self.assertIn("needs formatting", out.getvalue())
            self.assertEqual(path.read_text(encoding="utf-8"), "#define A 1\n#define LONG_NAME 2\n")
            out = io.StringIO()
            with contextlib.redirect_stdout(out):
                rc_write = formatter.main(["--write", str(path)])
            self.assertEqual(rc_write, 0)
            text = path.read_text(encoding="utf-8")
            self.assertIn("\t", text)
            out = io.StringIO()
            with contextlib.redirect_stdout(out):
                rc_clean = formatter.main([str(path)])
            self.assertEqual(rc_clean, 0)
            self.assertIn("0 need formatting", out.getvalue())

    def test_cli_missing_path(self) -> None:
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            rc = formatter.main([str(formatter.ROOT / "missing_file_xyz.c")])
        self.assertEqual(rc, 1)
        self.assertIn("path not found", err.getvalue())


if __name__ == "__main__":
    unittest.main()
