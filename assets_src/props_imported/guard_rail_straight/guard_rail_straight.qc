// Written by tools/blender/import_model.py; compile with tools/wine/studiomdl.sh assets_src/props_imported/guard_rail_straight/guard_rail_straight.qc
// Source: guard_rail_straight.glb
$modelname "kart/props/guard_rail_straight.mdl"
$cdmaterials "models/kart/props/"
$surfaceprop "metal"
$origin 0 0 0 -90  // undo studiomdl's default 90 degree turn, so the prop faces +X
$staticprop  // needed by prop_static; prop_dynamic takes it too

$body body "guard_rail_straight.smd"
$sequence idle "guard_rail_straight.smd" fps 1

$collisionmodel "guard_rail_straight_phys.smd"
{
	$mass 200
}
