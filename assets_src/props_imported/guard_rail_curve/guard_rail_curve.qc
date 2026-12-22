// Written by tools/blender/import_model.py; compile with tools/wine/studiomdl.sh assets_src/props_imported/guard_rail_curve/guard_rail_curve.qc
// Source: guard_rail_curve.glb
$modelname "kart/props/guard_rail_curve.mdl"
$cdmaterials "models/kart/props/"
$surfaceprop "metal"
$origin 0 0 0 -90  // undo studiomdl's default 90 degree turn, so the prop faces +X
$staticprop  // needed by prop_static; prop_dynamic takes it too

$body body "guard_rail_curve.smd"
$sequence idle "guard_rail_curve.smd" fps 1

$collisionmodel "guard_rail_curve_phys.smd"
{
	$mass 600
	$concave
}
