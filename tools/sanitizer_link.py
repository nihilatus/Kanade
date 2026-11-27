# PlatformIO post script for [env:native_asan].
# build_flags reach the compiler only; the sanitizer runtimes must also be
# named on the link line, or the test binary fails with undefined __asan_* /
# __ubsan_* symbols.
Import("env")

env.Append(LINKFLAGS=["-fsanitize=address,undefined"])
