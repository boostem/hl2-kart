// Written by tools/blender/import_model.py; compile with tools/wine/studiomdl.sh assets_src/props_imported/jersey_barrier/jersey_barrier.qc
// Source: concrete_road_barrier_1k.gltf
$modelname "kart/props/jersey_barrier.mdl"
$cdmaterials "models/kart/props/"
$surfaceprop "concrete"
$origin 0 0 0 -90  // undo studiomdl's default 90 degree turn, so the prop faces +X
$staticprop  // needed by prop_static; prop_dynamic takes it too

$body body "jersey_barrier.smd"
$sequence idle "jersey_barrier.smd" fps 1

$collisionmodel "jersey_barrier_phys.smd"
{
	$mass 2000
}
