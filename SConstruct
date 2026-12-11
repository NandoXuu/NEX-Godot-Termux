#!/usr/bin/env python
import os
from SCons.Script import Environment, Glob, SConscript, ARGUMENTS, Default

if not os.path.isdir("godot-cpp"):
    print("ERRO: godot-cpp ausente. Execute: git submodule update --init --recursive")
    Exit(1)

env = SConscript("godot-cpp/SConstruct")
env.Append(CPPPATH=["src", "nex"])
env.Append(CPPDEFINES=["NEX_GODOT_EXTENSION"])
env.Append(LIBS=["m"])
sources = Glob("src/*.cpp") + Glob("nex/nex.c")
os.makedirs("bin", exist_ok=True)
target = "bin/libnex_godot" + env["SHLIBSUFFIX"]
library = env.SharedLibrary(target=target, source=sources)
Default(library)
