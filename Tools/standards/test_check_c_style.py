"""Unit tests for Tools/standards/check_c_style.py."""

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

import check_c_style as checker  # noqa: E402

ROOT = checker.ROOT


def header_source() -> str:
    return (
        "/**\n"
        " * @file    sample.h\n"
        " * @brief   Test header.\n"
        " * @ingroup test_group\n"
        " */\n"
        "\n"
        "#ifndef SAMPLE_H\n"
        "#define SAMPLE_H\n"
        "\n"
        "#include <stdint.h>\n"
        "\n"
        "#endif /* SAMPLE_H */\n"
    )


def source_file() -> str:
    return (
        "/**\n"
        " * @file    sample.c\n"
        " * @brief   Test source.\n"
        " * @ingroup test_group\n"
        " */\n"
        "\n"
        "#include \"sample.h\"\n"
        "\n"
        "int sample_value(void);\n"
    )


def rules_for(path: Path, text: str) -> set[str]:
    return {e[0] for e in checker.check_source(path, text.encode("utf-8"))}


def has_rule(path: Path, text: str, rule: str) -> bool:
    return rule in rules_for(path, text)


def lines_for(path: Path, text: str, rule: str) -> list[int]:
    return [e[1] for e in checker.check_source(path, text.encode("utf-8")) if e[0] == rule]


class CheckerTests(unittest.TestCase):
    def test_valid_header_passes(self) -> None:
        self.assertEqual(checker.check_source(Path("sample.h"), header_source().encode()), [])

    def test_valid_source_passes(self) -> None:
        self.assertEqual(checker.check_source(Path("sample.c"), source_file().encode()), [])

    def test_valid_comments_and_literals_pass(self) -> None:
        text = source_file() + (
            "\n// Plain comment\n"
            "// TODO(owner): follow-up\n"
            "void sample(void)\n"
            "{\n"
            "\t//1. Numbered step\n"
            "\t//2. Second step\n"
            "\tuint32_t value = 0x03U;\n"
            "\tvalue = 1U << 4U;\n"
            "\tint x = 0;\t// trailing comment\n"
            "}\n"
        )
        self.assertEqual(checker.check_source(Path("sample.c"), text.encode()), [])

    def test_crlf_rejected(self) -> None:
        self.assertTrue(has_rule(Path("sample.c"), source_file().replace("\n", "\r\n"), "CST-01"))

    def test_missing_final_newline_rejected(self) -> None:
        self.assertTrue(has_rule(Path("sample.c"), source_file()[:-1], "CST-01"))

    def test_double_final_newline_rejected(self) -> None:
        self.assertTrue(has_rule(Path("sample.c"), source_file() + "\n", "CST-01"))

    def test_bom_rejected(self) -> None:
        raw = b"\xef\xbb\xbf" + source_file().encode("utf-8")
        self.assertTrue(any(e[0] == "CST-01" and "BOM" in e[2] for e in checker.check_source(Path("sample.c"), raw)))

    def test_non_utf8_rejected(self) -> None:
        self.assertTrue(has_rule(Path("sample.c"), "x", "CST-01"))
        raw = source_file().encode("utf-8") + b"\xff\n"
        self.assertTrue(any(e[0] == "CST-01" for e in checker.check_source(Path("sample.c"), raw)))

    def test_layout_violations_rejected(self) -> None:
        cases = {
            "    int x;": "CST-02",
            "int x; ": "CST-02",
            "int x = " + "0" * 121 + ";": "CST-02",
            "int x;\n\n\nint y;": "CST-02",
        }
        for bad, rule in cases.items():
            text = source_file().replace("int sample_value(void);", bad)
            self.assertTrue(has_rule(Path("sample.c"), text, rule), bad)

    def test_file_header_required(self) -> None:
        self.assertTrue(has_rule(Path("sample.c"), source_file().replace("/**", "/*", 1), "CST-03"))
        self.assertTrue(has_rule(Path("sample.c"), source_file().replace("sample.c", "other.c"), "CST-03"))
        self.assertTrue(has_rule(Path("sample.c"), source_file().replace("Test source.", ""), "CST-03"))
        self.assertTrue(has_rule(Path("sample.c"), source_file().replace(" * @ingroup test_group\n", ""), "CST-03"))
        self.assertTrue(has_rule(Path("sample.c"), source_file().replace("@ingroup test_group", "@ingroup"), "CST-03"))

    def test_file_header_needs_closing_block(self) -> None:
        broken = source_file().replace(" */\n", "\n", 1)
        self.assertTrue(has_rule(Path("sample.c"), broken, "CST-03"))

    def test_header_guard_required(self) -> None:
        self.assertTrue(has_rule(Path("sample.h"), header_source().replace("#ifndef SAMPLE_H\n#define SAMPLE_H\n\n", ""), "CST-04"))
        self.assertTrue(has_rule(Path("sample.h"), header_source().replace("/* SAMPLE_H */", ""), "CST-04"))

    def test_header_guard_must_be_first_directive(self) -> None:
        text = header_source().replace("#include <stdint.h>\n\n", "")
        text = text.replace("#ifndef SAMPLE_H", "#include <stdint.h>\n\n#ifndef SAMPLE_H")
        self.assertTrue(has_rule(Path("sample.h"), text, "CST-04"))

    def test_header_guard_must_match_define(self) -> None:
        text = header_source().replace("#define SAMPLE_H", "#define OTHER_H")
        self.assertTrue(has_rule(Path("sample.h"), text, "CST-04"))

    def test_header_guard_needs_final_endif(self) -> None:
        text = header_source().replace("#endif /* SAMPLE_H */\n", "")
        self.assertTrue(has_rule(Path("sample.h"), text, "CST-04"))

    def test_include_syntax_and_forbidden_include(self) -> None:
        self.assertTrue(has_rule(Path("sample.c"), source_file().replace("#include \"sample.h\"", "#include\"sample.h\""), "CST-05"))
        self.assertTrue(has_rule(Path("sample.c"), source_file().replace("#include \"sample.h\"", "#include  \"sample.h\""), "CST-05"))
        bad = source_file().replace('#include "sample.h"', '#include "stm32f446xx.h"')
        self.assertTrue(has_rule(ROOT / "Framework" / "Inc" / "sample.c", bad, "CST-05"))
        platform = source_file().replace('#include "sample.h"', '#include "stm32f446xx.h"')
        self.assertFalse(has_rule(ROOT / "Projects" / "NUCLEO_F446RE" / "main.c", platform, "CST-05"))
        rel = source_file().replace('#include "sample.h"', '#include "../sample.h"')
        self.assertTrue(has_rule(Path("sample.c"), rel, "CST-05"))

    def test_hex_literal_checks(self) -> None:
        for literal in ("0XE000E010U", "0xE000E01aU", "0x3"):
            text = source_file() + "\nuint32_t value = " + literal + ";\n"
            self.assertTrue(has_rule(Path("sample.c"), text, "CST-06"), literal)

    def test_hex_literals_in_comments_and_strings_ignored(self) -> None:
        text = source_file() + '\n// 0Xbad 0x3\nconst char *s = "0Xbad";\n'
        self.assertEqual(checker.check_source(Path("sample.c"), text.encode()), [])

    def test_suffix_and_shift_checks(self) -> None:
        for literal in ("0x03UL", "0x80000000", "1 << 4U", "2u", "2L"):
            text = source_file() + "\nuint32_t value = " + literal + ";\n"
            self.assertTrue(has_rule(Path("sample.c"), text, "CST-07"), literal)

    def test_comment_shape_and_todo_owner(self) -> None:
        bad_comment = source_file() + "\n//bad comment\n"
        self.assertTrue(has_rule(Path("sample.c"), bad_comment, "CST-08"))
        bad_todo = source_file() + "\n// TODO: missing owner\n"
        self.assertTrue(has_rule(Path("sample.c"), bad_todo, "CST-08"))
        trailing_todo = source_file() + "\nint x; // TODO fix later\n"
        self.assertTrue(has_rule(Path("sample.c"), trailing_todo, "CST-08"))
        block_todo = source_file() + "\n/* TODO(owner): ok */\n/* TODO: bad */\n"
        self.assertTrue(has_rule(Path("sample.c"), block_todo, "CST-08"))

    def test_comment_line_numbers(self) -> None:
        text = source_file() + "\n// ok\n//bad\n"
        self.assertEqual(lines_for(Path("sample.c"), text, "CST-08"), [12])

    def test_comments_and_strings_do_not_trigger_comment_rules(self) -> None:
        text = source_file() + (
            "\nconst char *text = \"//bad TODO: x\";\n"
            "char slash = '/';\t// ok\n"
            "/* block // inside */\n"
        )
        self.assertEqual(checker.check_source(Path("sample.c"), text.encode()), [])

    def test_multiline_block_comment_offsets(self) -> None:
        text = source_file() + "\n/*\n * TODO: no owner\n */\n"
        self.assertEqual(lines_for(Path("sample.c"), text, "CST-08"), [12])


    def test_step_comments_number_consecutively_within_function(self) -> None:
        good = source_file() + (
            "\nvoid first(void)\n"
            "{\n"
            "\t//1. first step\n"
            "\t//2. second step\n"
            "}\n"
            "\nvoid second(void)\n"
            "{\n"
            "\t//1. restarted step\n"
            "}\n"
        )
        self.assertEqual(checker.check_source(Path("sample.c"), good.encode()), [])

    def test_step_comments_out_of_order_rejected(self) -> None:
        bad = source_file() + (
            "\nvoid first(void)\n"
            "{\n"
            "    //1. first step\n"
            "    //3. skipped step\n"
            "}\n"
        )
        self.assertTrue(has_rule(Path("sample.c"), bad, "CST-09"))

    def test_step_comments_must_start_at_one(self) -> None:
        bad = source_file() + (
            "\nvoid first(void)\n"
            "{\n"
            "    //2. bad start\n"
            "}\n"
        )
        self.assertTrue(has_rule(Path("sample.c"), bad, "CST-09"))

    def test_step_comment_outside_function_rejected(self) -> None:
        bad = source_file() + "\n//1. outside\n"
        self.assertTrue(has_rule(Path("sample.c"), bad, "CST-09"))

    def test_step_comment_in_string_or_block_ignored(self) -> None:
        good = source_file() + (
            "\nvoid first(void)\n"
            "{\n"
            "\tconst char *s = \"//9. text\";\n"
            "\t/* //7. block */\n"
            "\t//1. real\n"
            "}\n"
        )
        self.assertEqual(checker.check_source(Path("sample.c"), good.encode()), [])

    def test_tab_alignment_rule(self) -> None:
        good = source_file() + (
            "\n#define A\t\t\t\t0x01U\n"
            "#define LONG_NAME\t\t0x02U\n"
        )
        self.assertEqual(checker.check_source(Path("sample.c"), good.encode()), [])
        bad = source_file() + (
            "\n#define A    0x01U\n"
            "#define LONG_NAME 0x02U\n"
        )
        self.assertTrue(has_rule(Path("sample.c"), bad, "CST-10"))

    def test_tab_indentation_accepted(self) -> None:
        good = source_file() + "\nvoid sample(void)\n{\n\tint x = 0;\n}\n"
        self.assertEqual(checker.check_source(Path("sample.c"), good.encode()), [])

    def test_third_party_runtime_is_out_of_scope(self) -> None:
        path = ROOT / "Platform" / "Common" / "Runtime" / "GCC" / "Newlib" / "syscalls.c"
        self.assertEqual(checker.check_source(path, b"not valid c\r\n"), [])

    def test_cli_missing_path_fails(self) -> None:
        out = io.StringIO()
        err = io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            rc = checker.main([str(ROOT / "does_not_exist.c")])
        self.assertEqual(rc, 1)
        self.assertIn("path not found", err.getvalue())

    def test_cli_clean_and_dirty_files(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            clean = Path(tmp) / "clean.c"
            clean.write_text(source_file().replace("sample.c", "clean.c"), encoding="utf-8", newline="\n")
            dirty = Path(tmp) / "dirty.c"
            dirty.write_text(
                source_file().replace("sample.c", "dirty.c") + "\n//bad\n",
                encoding="utf-8",
                newline="\n",
            )
            out = io.StringIO()
            with contextlib.redirect_stdout(out):
                rc_clean = checker.main([str(clean)])
                rc_dirty = checker.main([str(dirty)])
            self.assertEqual(rc_clean, 0)
            self.assertEqual(rc_dirty, 1)

    def test_cli_list_rules(self) -> None:
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            rc = checker.main(["--list-rules"])
        self.assertEqual(rc, 0)
        self.assertIn("CST-01", out.getvalue())
        self.assertIn("CST-08", out.getvalue())


if __name__ == "__main__":
    unittest.main()
