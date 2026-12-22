// Written by tools/blender/import_model.py; compile with tools/wine/studiomdl.sh assets_src/props_imported/flag_pole/flag_pole.qc
// Source: flag_pole.glb
$modelname "kart/props/flag_pole.mdl"
$cdmaterials "models/kart/props/"
$surfaceprop "metal"
$origin 0 0 0 -90  // undo studiomdl's default 90 degree turn, so the prop faces +X
$staticprop  // needed by prop_static; prop_dynamic takes it too

$body body "flag_pole.smd"
$sequence idle "flag_pole.smd" fps 1

$texturegroup "skinfamilies"
{
	{ "flag_chequered" }
	{ "flag_team" }
	{ "flag_marshal" }
}

$collisionmodel "flag_pole_phys.smd"
{
	$mass 100
}
