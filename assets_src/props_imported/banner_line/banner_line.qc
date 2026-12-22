// Written by tools/blender/import_model.py; compile with tools/wine/studiomdl.sh assets_src/props_imported/banner_line/banner_line.qc
// Source: banner_line.glb
$modelname "kart/props/banner_line.mdl"
$cdmaterials "models/kart/props/"
$surfaceprop "metal"
$origin 0 0 0 -90  // undo studiomdl's default 90 degree turn, so the prop faces +X
$staticprop  // needed by prop_static; prop_dynamic takes it too

$body body "banner_line.smd"
$sequence idle "banner_line.smd" fps 1

$collisionmodel "banner_line_phys.smd"
{
	$mass 100
	$concave
}
