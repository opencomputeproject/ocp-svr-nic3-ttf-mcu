import os
from SCons.Script import (AlwaysBuild, Builder, DefaultEnvironment)

env = DefaultEnvironment()

variant_file = os.path.join(env["PROJECT_DIR"], "include", "main.hpp")

if os.path.exists(variant_file):
    print("Touching main.hpp to force rebuild...")
    os.utime(variant_file, None)
