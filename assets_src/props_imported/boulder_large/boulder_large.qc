// Written by tools/blender/import_model.py; compile with tools/wine/studiomdl.sh assets_src/props_imported/boulder_large/boulder_large.qc
// Source: boulder_01_1k.gltf
$modelname "kart/props/boulder_large.mdl"
$cdmaterials "models/kart/props/"
$surfaceprop "rock"
$origin 0 0 0 -90  // undo studiomdl's default 90 degree turn, so the prop faces +X
$staticprop  // needed by prop_static; prop_dynamic takes it too

$body body "boulder_large.smd"
$sequence idle "boulder_large.smd" fps 1

$collisionmodel "boulder_large_phys.smd"
{
	$mass 8000
}
