"""PlatformIO pre-build action: patch Adafruit GFX's glcdfont.c.

The stock Adafruit GFX font is ASCII/CP437 only. yoRadio needs the CP1251
Cyrillic variant kept in fonts/glcdfont.c (see README: "Replace file
Arduino/libraries/Adafruit_GFX_Library/glcdfont.c with yoRadio/fonts/glcdfont.c").
Arduino IDE users do this by hand; here we do it automatically.
"""

import filecmp
import shutil
from pathlib import Path

Import("env")  # noqa: F821  (injected by PlatformIO)

LIB_NAME = "Adafruit GFX Library"
FONT = "glcdfont.c"

src = Path(env.subst("$PROJECT_DIR")) / "fonts" / FONT  # noqa: F821

dst = Path(env.subst("$PROJECT_LIBDEPS_DIR")) / env.subst("$PIOENV") / LIB_NAME / FONT  # noqa: F821

if not src.is_file():
    print("glcdfont: WARNING source %s not found, skipping" % src)
elif not dst.is_file():
    print("glcdfont: WARNING %s not found (deps not installed yet), skipping" % dst)
elif filecmp.cmp(str(src), str(dst), shallow=False):
    print("glcdfont: Adafruit GFX font already up to date (CP1251 Cyrillic)")
else:
    shutil.copyfile(str(src), str(dst))
    print("glcdfont: patched %s with CP1251 Cyrillic font from fonts/%s" % (dst, FONT))
