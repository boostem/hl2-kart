// Written by tools/blender/import_model.py; compile with tools/wine/studiomdl.sh assets_src/props_imported/boulder_small/boulder_small.qc
// Source: namaqualand_boulder_03_1k.gltf
$modelname "kart/props/boulder_small.mdl"
$cdmaterials "models/kart/props/"
$surfaceprop "rock"
$origin 0 0 0 -90  // undo studiomdl's default 90 degree turn, so the prop faces +X
$staticprop  // needed by prop_static; prop_dynamic takes it too

$body body "boulder_small.smd"
$sequence idle "boulder_small.smd" fps 1

$collisionmodel "boulder_small_phys.smd"
{
	$mass 2000
}
