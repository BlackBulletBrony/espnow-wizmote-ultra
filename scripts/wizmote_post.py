# PlatformIO POST script: create remote.wledN.json after a successful firmware build / POST-скрипт PlatformIO: создать remote.wledN.json после успешной сборки прошивки.
Import("env")

if env.IsIntegrationDump():
    Return()

import os
import sys
project_dir = env.subst("$PROJECT_DIR")
sys.path.insert(0, os.path.join(project_dir, "scripts"))
from wizmote_build_tools import allocate_codes, generate_remote_templates


def generate_templates_after_success(source, target, env):
    """Generate WLED templates only after the firmware image has been built."""
    allocation = allocate_codes(project_dir)
    files = generate_remote_templates(project_dir, allocation)
    print("\nWizMote remote.wledN.json templates created after successful firmware build:")
    for path in files:
        print("  %s" % path)


env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", generate_templates_after_success)
