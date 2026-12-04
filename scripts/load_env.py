import json
from pathlib import Path

Import("env")

keys = (
    "BLYNK_TEMPLATE_ID",
    "BLYNK_TEMPLATE_NAME",
    "BLYNK_AUTH_TOKEN",
    "BLYNK_SSID",
    "BLYNK_PASS",
)

settings = {}
dotenv = Path(env.subst("$PROJECT_DIR")) / ".env"
if dotenv.is_file():
    for line in dotenv.read_text(encoding="utf-8-sig").splitlines():
        key, separator, value = line.partition("=")
        key = key.strip()
        if separator and key in keys:
            value = value.strip()
            value = value.rstrip(";").strip()  # allow lines like KEY="value";
            if len(value) >= 2 and value[0] in ('"', "'") and value[-1] == value[0]:
                value = value[1:-1]
            settings[key] = value

build_dir = Path(env.subst("$BUILD_DIR"))
build_dir.mkdir(parents=True, exist_ok=True)
header = build_dir / "blynk_config.h"
contents = "#pragma once\n" + "".join(
    f"#define {key} {json.dumps(value, ensure_ascii=False)}\n"
    for key, value in settings.items()
)
if not header.exists() or header.read_text(encoding="utf-8") != contents:
    header.write_text(contents, encoding="utf-8")
env.Append(CPPPATH=[str(build_dir)])
