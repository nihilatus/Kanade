# PlatformIO pre script: add -Wmissing-declarations to src/ only.
# build_src_flags also reaches test/ and PlatformIO's generated unity_config.c,
# whose test and hook functions are external by design.
Import("env")

from pathlib import Path

src_dir = Path(env.subst("$PROJECT_SRC_DIR")).resolve()


def _add_src_warnings(env, node):
    path = Path(node.get_abspath()).resolve()
    try:
        path.relative_to(src_dir)
    except ValueError:
        return node
    return env.Object(
        node,
        CCFLAGS=[*env.get("CCFLAGS", []), "-Wmissing-declarations"],
    )


env.AddBuildMiddleware(_add_src_warnings)
