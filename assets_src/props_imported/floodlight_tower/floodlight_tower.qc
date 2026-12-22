// Written by tools/blender/import_model.py; compile with tools/wine/studiomdl.sh assets_src/props_imported/floodlight_tower/floodlight_tower.qc
// Source: floodlight_tower.glb
$modelname "kart/props/floodlight_tower.mdl"
$cdmaterials "models/kart/props/"
$surfaceprop "metal"
$origin 0 0 0 -90  // undo studiomdl's default 90 degree turn, so the prop faces +X
$staticprop  // needed by prop_static; prop_dynamic takes it too

$body body "floodlight_tower.smd"
$sequence idle "floodlight_tower.smd" fps 1

$collisionmodel "floodlight_tower_phys.smd"
{
	$mass 800
}
