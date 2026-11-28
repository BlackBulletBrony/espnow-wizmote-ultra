# PlatformIO PRE script: validate code allocation and generate the C++ lookup table.
# PRE-скрипт PlatformIO: проверить распределение кодов и создать C++-таблицу.
Import("env")

if env.IsIntegrationDump():
    Return()

import os
import sys
project_dir = env.subst("$PROJECT_DIR")
sys.path.insert(0, os.path.join(project_dir, "scripts"))
from wizmote_build_tools import allocate_codes, write_generated_header, print_code_table

try:
    allocation = allocate_codes(project_dir)
    header = write_generated_header(project_dir, allocation)
    print_code_table(allocation)
    print("Generated code map: %s" % header)
except Exception as error:
    print("\nWIZMOTE CONFIGURATION ERROR:\n%s\n" % error)
    raise
