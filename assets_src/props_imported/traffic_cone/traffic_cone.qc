// Written by tools/blender/import_model.py; compile with tools/wine/studiomdl.sh assets_src/props_imported/traffic_cone/traffic_cone.qc
// Source: traffic_cone.glb
$modelname "kart/props/traffic_cone.mdl"
$cdmaterials "models/kart/props/"
$surfaceprop "rubber"
$origin 0 0 0 -90  // undo studiomdl's default 90 degree turn, so the prop faces +X
$staticprop  // needed by prop_static; prop_dynamic takes it too

$body body "traffic_cone.smd"
$sequence idle "traffic_cone.smd" fps 1

$collisionmodel "traffic_cone_phys.smd"
{
	$mass 5
}
