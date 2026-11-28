# PlatformIO POST script: generate per-bank remoteN.json templates after firmware.bin.
# POST-скрипт PlatformIO: создать шаблоны remoteN.json после firmware.bin.
Import("env")

if env.IsIntegrationDump():
    Return()

import os
import sys
project_dir = env.subst("$PROJECT_DIR")
sys.path.insert(0, os.path.join(project_dir, "scripts"))
from wizmote_build_tools import allocate_codes, generate_remote_templates


def generate_templates_after_success(source, target, env):
    """SCons post-action callback. The third argument must be named env."""
    allocation = allocate_codes(project_dir)
    files = generate_remote_templates(project_dir, allocation)
    print("\nWizMote remote.json templates created after successful firmware build:")
    for path in files:
        print("  %s" % path)


env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", generate_templates_after_success)
