// Written by tools/blender/import_model.py; compile with tools/wine/studiomdl.sh assets_src/props_imported/grandstand_small/grandstand_small.qc
// Source: grandstand_small.glb
$modelname "kart/props/grandstand_small.mdl"
$cdmaterials "models/kart/props/"
$surfaceprop "concrete"
$origin 0 0 0 -90  // undo studiomdl's default 90 degree turn, so the prop faces +X
$staticprop  // needed by prop_static; prop_dynamic takes it too

$body body "grandstand_small.smd"
$sequence idle "grandstand_small.smd" fps 1

$collisionmodel "grandstand_small_phys.smd"
{
	$mass 5000
	$concave
}
