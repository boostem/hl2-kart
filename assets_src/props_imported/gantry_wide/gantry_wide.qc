// Written by tools/blender/import_model.py; compile with tools/wine/studiomdl.sh assets_src/props_imported/gantry_wide/gantry_wide.qc
// Source: gantry_wide.glb
$modelname "kart/props/gantry_wide.mdl"
$cdmaterials "models/kart/props/"
$surfaceprop "metal"
$origin 0 0 0 -90  // undo studiomdl's default 90 degree turn, so the prop faces +X
$staticprop  // needed by prop_static; prop_dynamic takes it too

$body body "gantry_wide.smd"
$sequence idle "gantry_wide.smd" fps 1

$collisionmodel "gantry_wide_phys.smd"
{
	$mass 3000
	$concave
}
