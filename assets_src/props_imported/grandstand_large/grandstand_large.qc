// Written by tools/blender/import_model.py; compile with tools/wine/studiomdl.sh assets_src/props_imported/grandstand_large/grandstand_large.qc
// Source: grandstand_large.glb
$modelname "kart/props/grandstand_large.mdl"
$cdmaterials "models/kart/props/"
$surfaceprop "concrete"
$origin 0 0 0 -90  // undo studiomdl's default 90 degree turn, so the prop faces +X
$staticprop  // needed by prop_static; prop_dynamic takes it too

$body body "grandstand_large.smd"
$sequence idle "grandstand_large.smd" fps 1

$collisionmodel "grandstand_large_phys.smd"
{
	$mass 9000
	$concave
}
