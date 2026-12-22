#!/usr/bin/env python3
"""Normal and exponent textures, and the VMTs, for the models with phong materials.

    tools/venv/bin/python tools/phong_materials.py      # the karts
    tools/venv/bin/python assets_src/items/make_materials.py   # the items, which uses this too

The Blender build scripts bake <name>_normal.png and <name>_exponent.png (tools/blender/bake_maps.py). The normal
map's alpha is the specular mask: it scales both the phong highlight and the env_cubemap reflection, so paint and
chrome shine and rubber barely does. The exponent texture's red is the phong exponent and its alpha the rim light
mask, both per part.

The kart colour is the entity's render colour (CHL2MP_Player::ApplyKartColor), which the shader multiplies into the
diffuse colour only; highlights and reflections stay untinted.
"""
from pathlib import Path

from img2vtf import FLAG_NORMAL, write_vmt, write_vtf

REPO = Path(__file__).resolve().parent.parent

# Karts: name -> (envmap tint, phong boost, rim light boost)
KARTS = {
    "kart_racer": (0.45, 4.0, 1.0),
    "kart_scrap": (0.3, 3.0, 0.7),
}


def phong_vmt(path, src_dir, name, surfaceprop, envmap, boost, rim):
    """Convert src_dir/<name>{,_normal,_exponent}.png and write the phong VMT for material <path><name>."""
    write_vtf(str(Path(src_dir) / (name + ".png")), path + name)
    write_vtf(str(Path(src_dir) / (name + "_normal.png")), path + name + "_normal", FLAG_NORMAL)
    write_vtf(str(Path(src_dir) / (name + "_exponent.png")), path + name + "_exponent")
    write_vmt(path + name, [
        '"VertexLitGeneric"', "{",
        '\t"$basetexture" "%s%s"' % (path, name),
        '\t"$bumpmap" "%s%s_normal"' % (path, name),
        '\t"$surfaceprop" "%s"' % surfaceprop,
        "",
        '\t"$phong" "1"',
        '\t"$phongexponenttexture" "%s%s_exponent"' % (path, name),
        '\t"$phongboost" "%g"' % boost,
        '\t"$phongfresnelranges" "[.3 .6 1]"',
        "",
        '\t"$envmap" "env_cubemap"',
        '\t"$envmaptint" "[%g %g %g]"' % (envmap, envmap, envmap),
        '\t"$normalmapalphaenvmapmask" "1"',
        "",
        '\t"$rimlight" "1"',
        '\t"$rimlightexponent" "4"',
        '\t"$rimlightboost" "%g"' % rim,
        '\t"$rimmask" "1"',
        "}"])


def main():
    for name, (envmap, boost, rim) in KARTS.items():
        phong_vmt("models/kart/", REPO / "assets_src" / name, name, "metal", envmap, boost, rim)


if __name__ == "__main__":
    main()
