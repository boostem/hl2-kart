// Written by tools/blender/import_model.py; compile with tools/wine/studiomdl.sh assets_src/props_imported/tire_stack/tire_stack.qc
// Source: tire_stack.glb
$modelname "kart/props/tire_stack.mdl"
$cdmaterials "models/kart/props/"
$surfaceprop "rubbertire"
$origin 0 0 0 -90  // undo studiomdl's default 90 degree turn, so the prop faces +X
$staticprop  // needed by prop_static; prop_dynamic takes it too

$body body "tire_stack.smd"
$sequence idle "tire_stack.smd" fps 1

$collisionmodel "tire_stack_phys.smd"
{
	$mass 100
}
