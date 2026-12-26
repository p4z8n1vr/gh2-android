"""Embed the PS2 material shaders with OpenGL ES bindings and clip coordinates."""

from pathlib import Path
import sys

SHADERS = Path(__file__).resolve().parents[1] / "src/host/shaders"


def shader(stage):
    source = (SHADERS / f"mesh.{stage}").read_text()
    source = source.replace("#version 450", """#version 310 es
precision highp float;
precision highp int;
precision highp sampler2D;""")
    source = source.replace("layout(push_constant)", "layout(std140, binding = 0)")
    source = source.replace("set = 0, ", "").replace("set = 1, ", "")
    # ES has no noperspective qualifier. Cancel perspective interpolation for fog.
    source = source.replace("noperspective ", "")
    if stage == "vert":
        # Linked uniform blocks have to match across both stages.
        source = source.replace("} pc;", "    int textBase;\n} pc;")
        source = source.replace("gl_Position = pc.mvp * pos;", """gl_Position = pc.mvp * pos;
    gl_Position.z = 2.0 * gl_Position.z - gl_Position.w;""")
        source = source.replace("vFogColor = data", "vFog *= gl_Position.w;\n        vFogColor = data")
    else:
        source = source.replace("color.rgb, vFog)", "color.rgb, vFog * gl_FragCoord.w)")
    return f'constexpr char {stage}[] = R"GLSL({source})GLSL";\n'


if __name__ == "__main__":
    Path(sys.argv[1]).write_text(shader("vert") + shader("frag"))
