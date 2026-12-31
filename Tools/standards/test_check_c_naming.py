#!/usr/bin/env python3
"""Self-tests for Tools/standards/check_c_naming.py."""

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

import check_c_naming as checker  # noqa: E402


def check_text(root: Path, rel: str, text: str) -> list[tuple[str, int, str]]:
    path = root / rel
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8", newline="\n")
    raw = path.read_bytes()
    allowed, scoped, _ = checker._collect_allowed([path], root)
    return checker.check_source(path, raw, root, allowed, scoped)


class NamingRuleTests(unittest.TestCase):
    def test_valid_policy_file_has_no_errors(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            text = '''\
#include <stdint.h>

#define APP_MAX_COUNT 4U

typedef struct
{
\tuint32_t pin_number;
} AppLedConfig_t;

enum
{
\tAPP_STATE_OFF = 0
};

static uint32_t sAppLedData;
uint32_t gAppLed;

static void update_led(uint32_t pin_number)
{
\tuint32_t count = 0U;
\t(void)count;
\t(void)pin_number;
}

static inline uint32_t HAL_GPIO_Value(void)
{
\treturn 0U;
}

void App_Led_Init(void)
{
\tupdate_led(sAppLedData);
\t(void)gAppLed;
}
'''
            self.assertEqual(check_text(Path(tmp), "Framework/Src/app/app_led.c", text), [])

    def test_file_name_rules(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            bad_example = check_text(root, "Projects/BOARD/Examples/01_LedToggle.c", "int main(void) { return 0; }\n")
            self.assertEqual([e[0] for e in bad_example], ["NAM-01"])
            good_example = check_text(root, "Projects/BOARD/Examples/01_led_toggle.c", "int main(void) { return 0; }\n")
            self.assertEqual(good_example, [])
            bad_file = check_text(root, "Framework/Src/app/BadFile.c", "void app_init(void) {}\n")
            self.assertEqual([e[0] for e in bad_file], ["NAM-01"])

    def test_static_file_scope_prefix(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            bad = check_text(root, "Framework/Src/app/app.c",
                             "static uint32_t g_wrong = 0U;\n")
            self.assertIn("NAM-02", [e[0] for e in bad])
            bad_array = check_text(root, "Framework/Src/app/app.c",
                                   "static const uint32_t table[] = { 1U, 2U };\n")
            self.assertIn("NAM-02", [e[0] for e in bad_array])
            good = check_text(root, "Framework/Src/app/app.c",
                              "static const uint32_t sTable[] = { 1U, 2U };\n")
            self.assertEqual(good, [])

    def test_external_global_prefix_and_ops_exception(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            bad = check_text(root, "Framework/Src/app/app.c",
                             "uint32_t bad_global = 0U;\n")
            self.assertIn("NAM-03", [e[0] for e in bad])
            good = check_text(root, "Framework/Src/app/app.c",
                              "uint32_t gGoodGlobal = 0U;\n")
            self.assertEqual(good, [])
            ops = check_text(root, "Platform/HAL/hal.c",
                             "const Fake_Ops_t STM32F4_GPIO_Ops = { 0 };\n")
            self.assertEqual(ops, [])

    def test_variable_parameter_field_and_local_static_shape(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            cases = [
                "void helper(uint32_t PinNumber) { (void)PinNumber; }\n",
                "void helper(void) { uint32_t badLocal = 0U; (void)badLocal; }\n",
                "typedef struct { uint32_t pinNumber; } BadConfig_t;\n",
                "void helper(void) { static uint32_t gLocal = 0U; (void)gLocal; }\n",
                "void helper(void) { static uint32_t sLocal = 0U; (void)sLocal; }\n",
                "void helper(void) { uint32_t OVER8 = 0U; (void)OVER8; }\n",
            ]
            for text in cases:
                with self.subTest(text=text):
                    errors = check_text(root, "Framework/Src/app/app.c", text)
                    self.assertIn("NAM-04", [e[0] for e in errors])

    def test_static_function_style_and_public_inline_exception(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            bad = check_text(root, "Framework/Src/app/app.c",
                             "static void BadHelper(void) {}\n")
            self.assertIn("NAM-05", [e[0] for e in bad])
            good = check_text(root, "Framework/Src/app/app.c",
                              "static void good_helper(void) {}\n")
            self.assertEqual(good, [])
            public = check_text(root, "Framework/Inc/hal/hal_gpio.h",
                                "static inline uint32_t HAL_GPIO_Value(void) { return 0U; }\n")
            self.assertEqual(public, [])

    def test_os_layer_prefix_names_and_descriptors(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            header = '''\
#ifndef OS_TIME_H
#define OS_TIME_H

#include <stdint.h>

#include "common/common_status.h"

#define OS_CAPABILITY_TIME (1U << 0)

typedef struct
{
\tuint32_t reserved;
} OS_Capabilities_t;

typedef struct
{
\tuint32_t reserved;
} OS_Time_Ops_t;

typedef struct
{
\tconst OS_Time_Ops_t *ops;
\tvoid *context;
} OS_Time_Handle_t;

typedef enum
{
\tOS_TIME_MODE_TICK = 0,
\tOS_TIME_MODE_COUNTER
} OS_Time_Mode_t;

static inline FW_Status_t OS_Time_Get(OS_Time_Handle_t *handle, uint32_t *now_ms)
{
\tif ((handle == NULL) || (now_ms == NULL))
\t{
\t\treturn (FW_Status_t)0;
\t}
\treturn (FW_Status_t)1;
}

#endif /* OS_TIME_H */
'''
            self.assertEqual(check_text(root, "Framework/Inc/os/os_time.h", header), [])
            ops = check_text(
                root,
                "Platform/OS/BareMetal/Src/os_baremetal_time.c",
                "const OS_Time_Ops_t OS_BareMetal_Time_Ops = { 0 };\n"
                "const OS_Capabilities_t OS_BareMetal_Capabilities = { 0U };\n",
            )
            self.assertEqual(ops, [])

    def test_os_public_header_rejects_non_prefixed_names(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            header = '''\
#ifndef TIME_BAD_H
#define TIME_BAD_H

#define TIME_BAD_MACRO 1U

typedef struct
{
\tuint32_t flags;
} Time_Handle_t;

typedef enum
{
\tTIME_MODE_OFF = 0
} OS_Time_Mode_t;

static inline uint32_t time_get(OS_Time_Mode_t *mode)
{
\treturn 0U;
}

#endif /* TIME_BAD_H */
'''
            errors = check_text(root, "Framework/Inc/os/os_time.h", header)
            messages = [e[2] for e in errors if e[0] == "NAM-06"]
            self.assertIn("OS Interface public macro must use OS_ prefix: TIME_BAD_H", messages)
            self.assertIn("OS Interface public macro must use OS_ prefix: TIME_BAD_MACRO", messages)
            self.assertIn("OS Interface public type must use OS_ prefix: Time_Handle_t", messages)
            self.assertIn("OS Interface public enumerator must use OS_ prefix: TIME_MODE_OFF", messages)
            self.assertIn("OS Interface public function must use OS_ prefix: time_get", messages)
            self.assertIn("NAM-06", [e[0] for e in errors])

    def test_os_invalid_exported_names(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            bad_cases = [
                "const OS_Time_Ops_t BareMetal_Time_Ops = { 0 };\n",
                "const OS_Time_Ops_t OS_Time_Ops = { 0 };\n",
                "const OS_Time_Ops_t OS_baremetal_Time_Ops = { 0 };\n",
                "const OS_Capabilities_t OS_BareMetal_Caps = { 0U };\n",
                "const OS_Time_Ops_t os_baremetal_time_ops = { 0 };\n",
            ]
            for text in bad_cases:
                with self.subTest(text=text):
                    errors = check_text(
                        root, "Platform/OS/BareMetal/Src/os_baremetal_time.c", text
                    )
                    self.assertIn("NAM-03", [e[0] for e in errors])

    def test_register_map_header_is_exempt(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            rel = "Platform/STM32/STM32F4/STM32F446RE/Driver/Inc/stm32f446xx.h"
            errors = check_text(root, rel,
                                "typedef struct { volatile uint32_t MODER; } RegisterMap_t;\n"
                                "uint32_t badName = 0U;\n")
            self.assertEqual(errors, [])


class CliAndScopeTests(unittest.TestCase):
    def test_list_rules(self) -> None:
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            code = checker.main(["--list-rules"])
        self.assertEqual(code, 0)
        for rule in ("NAM-01", "NAM-02", "NAM-03", "NAM-04", "NAM-05", "NAM-06"):
            self.assertIn(f"{rule}:", out.getvalue())

    def test_cli_exit_codes_and_missing_path(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            bad = root / "Framework" / "Src" / "app" / "app.c"
            bad.parent.mkdir(parents=True, exist_ok=True)
            bad.write_text("static uint32_t g_wrong = 0U;\n", encoding="utf-8")
            out, err = io.StringIO(), io.StringIO()
            with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
                code = checker.main([str(bad)])
            self.assertEqual(code, 1)
            self.assertIn("NAM-02", out.getvalue())
            out, err = io.StringIO(), io.StringIO()
            with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
                code = checker.main([str(root / "missing.c")])
            self.assertEqual(code, 1)
            self.assertIn("path not found", err.getvalue())

    def test_vendor_paths_are_excluded(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            vendor = root / "Platform" / "CMSIS" / "badName.c"
            vendor.parent.mkdir(parents=True, exist_ok=True)
            vendor.write_text("static uint32_t g_wrong = 0U;\n", encoding="utf-8")
            framework = root / "Framework" / "Src" / "app" / "app.c"
            framework.parent.mkdir(parents=True, exist_ok=True)
            framework.write_text("static uint32_t sGood = 0U;\n", encoding="utf-8")
            files, missing = checker.iter_files([], root)
            self.assertEqual(missing, [])
            self.assertEqual(files, [framework])
            self.assertTrue(checker.is_vendor(vendor, root))

    def test_repository_scan_has_no_violations(self) -> None:
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            code = checker.main([])
        self.assertEqual(code, 0, out.getvalue())
        self.assertIn("0 violation(s).", out.getvalue())


if __name__ == "__main__":
    unittest.main()
