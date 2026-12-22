// Written by tools/blender/import_model.py; compile with tools/wine/studiomdl.sh assets_src/props_imported/pit_garage/pit_garage.qc
// Source: pit_garage.glb
$modelname "kart/props/pit_garage.mdl"
$cdmaterials "models/kart/props/"
$surfaceprop "metal"
$origin 0 0 0 -90  // undo studiomdl's default 90 degree turn, so the prop faces +X
$staticprop  // needed by prop_static; prop_dynamic takes it too

$body body "pit_garage.smd"
$sequence idle "pit_garage.smd" fps 1

$collisionmodel "pit_garage_phys.smd"
{
	$mass 5000
	$concave
}
