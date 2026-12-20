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


def api_header(body: str) -> str:
    return header_source().replace("#endif /* SAMPLE_H */\n", body + "\n#endif /* SAMPLE_H */\n")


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

    def test_cst11_valid_control_braces_allman(self) -> None:
        text = source_file() + (
            "\nint sample_ctrl(int value)\n"
            "{\n"
            "\tif (value > 0)\n"
            "\t{\n"
            "\t\treturn 1;\n"
            "\t}\n"
            "\telse if (value < 0)\n"
            "\t{\n"
            "\t\treturn -1;\n"
            "\t}\n"
            "\n"
            "\tfor (int i = 0; i < value; i++)\n"
            "\t{\n"
            "\t\tvalue += i;\n"
            "\t}\n"
            "\n"
            "\twhile (value > 100)\n"
            "\t{\n"
            "\t\tvalue--;\n"
            "\t}\n"
            "\n"
            "\tdo\n"
            "\t{\n"
            "\t\tvalue++;\n"
            "\t}\n"
            "\twhile (value < 0);\n"
            "\n"
            "\tswitch (value)\n"
            "\t{\n"
            "\t\tcase 0:\n"
            "\t\t\treturn 0;\n"
            "\t\tdefault:\n"
            "\t\t\tbreak;\n"
            "\t}\n"
            "\n"
            "\treturn value;\n"
            "}\n"
        )
        self.assertEqual(checker.check_source(Path("sample.c"), text.encode()), [])

    def test_cst11_requires_braces_for_control_bodies(self) -> None:
        bodies = {
            "if": "\tif (value > 0) value = 1;\n",
            "else": "\tif (value > 0)\n\t{\n\t\tvalue = 1;\n\t}\n\telse\n\t\tvalue = 2;\n",
            "for": "\tfor (int i = 0; i < 3; i++) value++;\n",
            "while": "\twhile (value > 0) value--;\n",
            "switch": "\tswitch (value) value = 1;\n",
            "do": "\tdo value++; while (value < 0);\n",
        }
        for keyword, body in bodies.items():
            text = source_file() + (
                "\nvoid sample_fn(int value)\n"
                "{\n"
                + body +
                "}\n"
            )
            self.assertTrue(has_rule(Path("sample.c"), text, "CST-11"), keyword)

    def test_cst11_allman_opening_brace_required(self) -> None:
        function_same_line = source_file() + (
            "\nvoid sample_fn(int value) {\n"
            "\t(void)value;\n"
            "}\n"
        )
        self.assertTrue(has_rule(Path("sample.c"), function_same_line, "CST-11"))
        comparison_same_line = source_file() + (
            "\nvoid sample_fn(int value)\n"
            "{\n"
            "\tif (value == 1) {\n"
            "\t\t(void)value;\n"
            "\t}\n"
            "}\n"
        )
        self.assertTrue(has_rule(Path("sample.c"), comparison_same_line, "CST-11"))
        struct_same_line = source_file() + "\nstruct sample { int value; };\n"
        self.assertTrue(has_rule(Path("sample.c"), struct_same_line, "CST-11"))

    def test_cst11_initializer_and_compound_literal_braces_allowed(self) -> None:
        text = source_file() + (
            "\nvoid sample_fn(void)\n"
            "{\n"
            "\tstatic const int values[] = { 1, 2 };\n"
            "\tstruct sample pair = (struct sample){ 1 };\n"
            "\t(void)values;\n"
            "\t(void)pair;\n"
            "}\n"
        )
        self.assertFalse(has_rule(Path("sample.c"), text, "CST-11"))

    def test_cst12_one_statement_and_declaration_per_line(self) -> None:
        text = source_file() + (
            "\nint sample_fn(void)\n"
            "{\n"
            "\tint a = 0;\n"
            "\ta = 1; a = 2;\n"
            "\tint b = 0, c = 1;\n"
            "\treturn a + b + c;\n"
            "}\n"
        )
        errors = checker.check_source(Path("sample.c"), text.encode())
        messages = [e[2] for e in errors if e[0] == "CST-12"]
        self.assertIn("one statement per line", messages)
        self.assertIn("one declaration per line", messages)

    def test_cst12_for_headers_exempt_from_one_statement_rule(self) -> None:
        text = source_file() + (
            "\nint sample_fn(void)\n"
            "{\n"
            "\tint total = 0;\n"
            "\n"
            "\tfor (int i = 0;\n"
            "\t\t\ti < 3;\n"
            "\t\t\ti++)\n"
            "\t{\n"
            "\t\ttotal += i;\n"
            "\t}\n"
            "\n"
            "\treturn total;\n"
            "}\n"
        )
        self.assertFalse(has_rule(Path("sample.c"), text, "CST-12"))

    def test_cst12_pointer_star_binds_to_name(self) -> None:
        bad = source_file() + (
            "\nvoid sample_fn(uint32_t *value, uint32_t* other, void * context)\n"
            "{\n"
            "\t(void)value;\n"
            "\t(void)other;\n"
            "\t(void)context;\n"
            "}\n"
        )
        self.assertTrue(has_rule(Path("sample.c"), bad, "CST-12"))
        good = source_file() + (
            "\nvoid sample_fn(uint32_t *value, uint32_t\t*other)\n"
            "{\n"
            "\t(void)value;\n"
            "\t(void)other;\n"
            "}\n"
        )
        self.assertFalse(has_rule(Path("sample.c"), good, "CST-12"))

    def test_cst12_cast_spacing(self) -> None:
        bad = source_file() + (
            "\nuint32_t sample_fn(uint32_t value)\n"
            "{\n"
            "\treturn (uint32_t) value;\n"
            "}\n"
        )
        self.assertTrue(has_rule(Path("sample.c"), bad, "CST-12"))
        consecutive_bad = source_file() + (
            "\nconst char *sample_fn(void)\n"
            "{\n"
            "\treturn (const char *)(uintptr_t) 0U;\n"
            "}\n"
        )
        self.assertTrue(has_rule(Path("sample.c"), consecutive_bad, "CST-12"))
        good = source_file() + (
            "\nuint32_t sample_fn(uint32_t value)\n"
            "{\n"
            "\tconst char *line = (const char *)(uintptr_t)\"\\r\\n\";\n"
            "\tconst char *text = \"(uint32_t) value\";\n"
            "\t(void)line;\n"
            "\t(void)text;\n"
            "\treturn (uint32_t)value;\n"
            "}\n"
        )
        self.assertFalse(has_rule(Path("sample.c"), good, "CST-12"))

    def test_cst12_operator_spacing(self) -> None:
        bad_bodies = {
            "assign": "\tvalue=1;\n",
            "compound": "\tvalue +=1;\n",
            "compare": "\tif (value==1)\n\t{\n\t\tvalue = 2;\n\t}\n",
            "logical": "\tif ((value > 0)&&(value < 10))\n\t{\n\t\tvalue = 2;\n\t}\n",
            "add": "\tvalue = value+1;\n",
            "bitwise": "\tvalue = value &1;\n",
            "divide": "\tvalue = value /1;\n",
            "multiply": "\tvalue = value*2;\n",
            "multiply uppercase": "\tvalue = AB*2;\n",
            "sizeof multiply": "\tvalue = (int)sizeof(uint32_t)*2;\n",
        }
        for name, body in bad_bodies.items():
            text = source_file() + (
                "\nint sample_fn(int value)\n"
                "{\n"
                + body +
                "\treturn value;\n"
                "}\n"
            )
            self.assertTrue(has_rule(Path("sample.c"), text, "CST-12"), name)

        good = source_file() + (
            "\nint sample_fn(int value, int *ptr)\n"
            "{\n"
            "\tint result;\n"
            "\tbool flag = (value > 0);\n"
            "\n"
            "\tresult = -value;\n"
            "\tresult = +value;\n"
            "\tresult = *ptr;\n"
            "\tresult = (value & 1) | (value ^ 2);\n"
            "\tresult = value / 2;\n"
            "\tresult = value % 2;\n"
            "\tresult = value * 2;\n"
            "\tresult += 1;\n"
            "\tif ((value != 0) && (result < 10) && (result >= 0))\n"
            "\t{\n"
            "\t\tresult = value + 1;\n"
            "\t}\n"
            "\t*ptr = result;\n"
            "\tif (flag && (ptr != NULL))\n"
            "\t{\n"
            "\t\treturn result;\n"
            "\t}\n"
            "\treturn result;\n"
            "}\n"
        )
        self.assertFalse(has_rule(Path("sample.c"), good, "CST-12"))

    def test_cst13_include_order_and_group_separation(self) -> None:
        good = source_file().replace(
            '#include "sample.h"',
            '#include "sample.h"\n\n'
            '#include <stdint.h>\n'
            '#include <tgmath.h>\n\n'
            '#include "common/common_status.h"\n\n'
            '#include "stm32f4_hal_gpio.h"\n\n'
            '#include <core_cm4.h>',
        )
        self.assertEqual(checker.check_source(Path("sample.c"), good.encode()), [])
        wrong_order = source_file().replace(
            '#include "sample.h"',
            '#include "sample.h"\n\n#include "stm32f4_hal_gpio.h"\n\n#include <stdint.h>',
        )
        self.assertTrue(has_rule(Path("sample.c"), wrong_order, "CST-13"))
        no_blank = source_file().replace(
            '#include "sample.h"',
            '#include "sample.h"\n#include <stdint.h>',
        )
        self.assertTrue(has_rule(Path("sample.c"), no_blank, "CST-13"))
        path_header = source_file().replace(
            '#include "sample.h"',
            '#include "dev/sample.h"\n\n#include <stdint.h>',
        )
        self.assertFalse(has_rule(Path("sample.c"), path_header, "CST-13"))

    def test_cst14_valid_public_header_docs(self) -> None:
        body = (
            "/**\n"
            " * @brief Sample operation.\n"
            " *\n"
            " * @param[in]  value  Input value.\n"
            " * @param[out] result Output result.\n"
            " *\n"
            " * @return Status code.\n"
            " */\n"
            "int sample_operation(int value, int *result);\n"
            "\n"
            "/**\n"
            " * @brief Static inline helper.\n"
            " *\n"
            " * @param[in] value Input value.\n"
            " *\n"
            " * @return Doubled value.\n"
            " */\n"
            "static inline int sample_double(int value)\n"
            "{\n"
            "\treturn value * 2;\n"
            "}\n"
            "\n"
            "/**\n"
            " * @brief Bump a value in place.\n"
            " *\n"
            " * @param[in,out] value Value to bump.\n"
            " */\n"
            "void sample_bump(int *value);\n"
            "\n"
            "/**\n"
            " * @brief Callback hook.\n"
            " */\n"
            "typedef void (*sample_callback_t)(int value);\n"
        )
        text = api_header(body)
        self.assertEqual(checker.check_source(Path("sample.h"), text.encode()), [])

    def test_cst14_missing_or_incomplete_doc_blocks(self) -> None:
        cases = {
            "missing block": "int sample_value(void);\n",
            "plain block": "/* @brief Not Doxygen. */\nint sample_value(void);\n",
            "missing brief": "/**\n * @return Value.\n */\nint sample_value(void);\n",
            "missing param": (
                "/**\n"
                " * @brief Add two values.\n"
                " *\n"
                " * @param[in] left Left value.\n"
                " *\n"
                " * @return Sum.\n"
                " */\n"
                "int sample_add(int left, int right);\n"
            ),
            "unknown param": (
                "/**\n"
                " * @brief Add two values.\n"
                " *\n"
                " * @param[in] left Left value.\n"
                " * @param[in] other Unknown value.\n"
                " *\n"
                " * @return Sum.\n"
                " */\n"
                "int sample_add(int left, int right);\n"
            ),
            "missing return": (
                "/**\n"
                " * @brief Read value.\n"
                " *\n"
                " * @param[in] value Input value.\n"
                " */\n"
                "int sample_value(int value);\n"
            ),
            "pointer return": (
                "/**\n"
                " * @brief Get pointer.\n"
                " *\n"
                " * @param[in] value Input value.\n"
                " */\n"
                "void *sample_ptr(int value);\n"
            ),
            "inline missing": (
                "static inline int sample_double(int value)\n"
                "{\n"
                "\treturn value * 2;\n"
                "}\n"
            ),
        }
        for name, body in cases.items():
            text = api_header(body)
            self.assertTrue(has_rule(Path("sample.h"), text, "CST-14"), name)

    def test_cst14_void_function_without_return_tag_is_valid(self) -> None:
        body = (
            "/**\n"
            " * @brief Reset a value.\n"
            " *\n"
            " * @param[in] value New value.\n"
            " */\n"
            "void sample_reset(int value);\n"
        )
        self.assertFalse(has_rule(Path("sample.h"), api_header(body), "CST-14"))

    def test_cst14_function_pointer_typedef_skipped(self) -> None:
        body = "typedef void (*sample_callback_t)(int value);\n"
        self.assertFalse(has_rule(Path("sample.h"), api_header(body), "CST-14"))

    def test_cst15_header_static_variables_rejected(self) -> None:
        body = "static int sample_state;\n"
        self.assertTrue(has_rule(Path("sample.h"), api_header(body), "CST-15"))

    def test_cst15_blank_line_after_open_brace_rejected(self) -> None:
        text = source_file() + (
            "\nvoid sample_fn(void)\n"
            "{\n"
            "\n"
            "\t(void)0;\n"
            "}\n"
        )
        self.assertTrue(has_rule(Path("sample.c"), text, "CST-15"))

    def test_cst15_blank_line_before_close_brace_rejected(self) -> None:
        function = source_file() + (
            "\nvoid sample_fn(void)\n"
            "{\n"
            "\t(void)0;\n"
            "\n"
            "}\n"
        )
        self.assertTrue(has_rule(Path("sample.c"), function, "CST-15"))
        struct = source_file() + (
            "\ntypedef struct\n"
            "{\n"
            "\tint value;\n"
            "\n"
            "} sample_t;\n"
        )
        self.assertTrue(has_rule(Path("sample.c"), struct, "CST-15"))

    def test_cst11_rejects_control_after_closing_brace(self) -> None:
        bodies = {
            "else-if": (
                "\tif (value > 0)\n"
                "\t{\n"
                "\t\treturn 1;\n"
                "\t} else if (value < 0) return -1;\n"
                "\treturn 0;\n"
            ),
            "else": (
                "\tif (value > 0)\n"
                "\t{\n"
                "\t\treturn 1;\n"
                "\t} else return -1;\n"
                "\treturn 0;\n"
            ),
        }
        for name, body in bodies.items():
            text = source_file() + (
                "\nint sample_fn(int value)\n"
                "{\n"
                + body +
                "}\n"
            )
            messages = [e[2] for e in checker.check_source(Path("sample.c"), text.encode()) if e[0] == "CST-11"]
            self.assertIn("closing '}' and control statement must be on separate lines", messages, name)
            self.assertTrue(any("body must be braced" in m for m in messages), name)

    def test_cst11_unbraced_do_reports_one_brace_error(self) -> None:
        text = source_file() + (
            "\nvoid sample_fn(int value)\n"
            "{\n"
            "\tdo\n"
            "\t\tvalue++;\n"
            "\twhile (value < 3);\n"
            "}\n"
        )
        messages = [e[2] for e in checker.check_source(Path("sample.c"), text.encode()) if e[0] == "CST-11"]
        self.assertIn("do body must be braced", messages)
        self.assertFalse(any("while body must be braced" in m for m in messages))

    def test_cst12_pointer_declarator_and_operator_contexts(self) -> None:
        signature = source_file() + "\nvoid sample_fn(mytype *value);\n"
        self.assertFalse(has_rule(Path("sample.c"), signature, "CST-12"))
        local = source_file() + (
            "\nvoid sample_fn(void)\n"
            "{\n"
            "\tmytype *value = NULL;\n"
            "\t(void)value;\n"
            "}\n"
        )
        self.assertFalse(has_rule(Path("sample.c"), local, "CST-12"))
        for statement in ("\tint y = (A*B);\n", "\tvalue = foo(A*B);\n"):
            text = source_file() + (
                "\nint sample_fn(int value, int A, int B)\n"
                "{\n"
                + statement +
                "\treturn value + A + B;\n"
                "}\n"
            )
            self.assertTrue(has_rule(Path("sample.c"), text, "CST-12"), statement)
        volatile_bad = source_file() + (
            "\nvoid sample_fn(void)\n"
            "{\n"
            "\tuint8_t volatile* p = NULL;\n"
            "\t(void)p;\n"
            "}\n"
        )
        self.assertTrue(has_rule(Path("sample.c"), volatile_bad, "CST-12"))
        volatile_good = source_file() + (
            "\nvoid sample_fn(void)\n"
            "{\n"
            "\tuint8_t volatile *p = NULL;\n"
            "\t(void)p;\n"
            "}\n"
        )
        self.assertFalse(has_rule(Path("sample.c"), volatile_good, "CST-12"))

    def test_cst12_cast_type_forms_and_compound_literal(self) -> None:
        bad_statements = (
            "\tvalue = (unsigned) v;\n",
            "\tvalue = (unsigned long long) v;\n",
            "\tvalue = (volatile uint32_t) v;\n",
        )
        for statement in bad_statements:
            text = source_file() + (
                "\nvoid sample_fn(uint32_t value, uint32_t v)\n"
                "{\n"
                + statement +
                "\t(void)value;\n"
                "}\n"
            )
            self.assertTrue(has_rule(Path("sample.c"), text, "CST-12"), statement)
        good = source_file() + (
            "\nvoid sample_fn(int value, uint32_t v)\n"
            "{\n"
            "\tstruct sample pair = (struct sample) { 1 };\n"
            "\tconst uint32_t *ptr = (const volatile uint32_t *)(uintptr_t)0U;\n"
            "\tvalue = (int)sizeof (uint32_t) * 2;\n"
            "\t(void)pair;\n"
            "\t(void)ptr;\n"
            "\t(void)v;\n"
            "\t(void)value;\n"
            "}\n"
        )
        self.assertFalse(has_rule(Path("sample.c"), good, "CST-12"))

    def test_cst14_header_declaration_edge_cases(self) -> None:
        allowed = (
            '_Static_assert(1, "ok");\n',
            "DECLARE_THING(sample_thing);\n",
            (
                "/**\n"
                " * @brief Weak hook.\n"
                " */\n"
                "__attribute__((weak)) void sample_foo(void);\n"
            ),
            (
                "/**\n"
                " * @brief Conditional API.\n"
                " *\n"
                " * @param[in] value Input value.\n"
                " *\n"
                " * @return Status code.\n"
                " */\n"
                "#ifdef FEATURE\n"
                "int sample_foo(int value);\n"
                "#endif\n"
            ),
            (
                "/**\n"
                " * @brief Panic.\n"
                " *\n"
                " * @param[in] code Panic code.\n"
                " */\n"
                "_Noreturn void sample_panic(int code);\n"
            ),
        )
        for body in allowed:
            self.assertFalse(has_rule(Path("sample.h"), api_header(body), "CST-14"), body)

    def test_cst15_header_static_variable_forms(self) -> None:
        bodies = (
            "static const uint32_t mask = (1U << 3);\n",
            "static int (*hook)(void);\n",
            "static\tint sample_state;\n",
            "const static int qualified_state = 0;\n",
        )
        for body in bodies:
            self.assertTrue(has_rule(Path("sample.h"), api_header(body), "CST-15"), body)
        inline = (
            "/**\n"
            " * @brief Identity helper.\n"
            " *\n"
            " * @param[in] value Input value.\n"
            " *\n"
            " * @return Input value.\n"
            " */\n"
            "static inline int sample_inline(int value)\n"
            "{\n"
            "\treturn value;\n"
            "}\n"
        )
        self.assertFalse(has_rule(Path("sample.h"), api_header(inline), "CST-15"))
        function_proto = (
            "/**\n"
            " * @brief Register callback.\n"
            " *\n"
            " * @param[in] callback Callback pointer.\n"
            " */\n"
            "static void sample_register(void (*callback)(int value));\n"
        )
        self.assertFalse(has_rule(Path("sample.h"), api_header(function_proto), "CST-15"))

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
        self.assertIn("CST-14", out.getvalue())


if __name__ == "__main__":
    unittest.main()
