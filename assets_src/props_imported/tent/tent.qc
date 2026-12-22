// Written by tools/blender/import_model.py; compile with tools/wine/studiomdl.sh assets_src/props_imported/tent/tent.qc
// Source: tent.glb
$modelname "kart/props/tent.mdl"
$cdmaterials "models/kart/props/"
$surfaceprop "metal"
$origin 0 0 0 -90  // undo studiomdl's default 90 degree turn, so the prop faces +X
$staticprop  // needed by prop_static; prop_dynamic takes it too

$body body "tent.smd"
$sequence idle "tent.smd" fps 1

$collisionmodel "tent_phys.smd"
{
	$mass 100
	$concave
}
