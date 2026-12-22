// Written by tools/blender/import_model.py; compile with tools/wine/studiomdl.sh assets_src/props_imported/billboard/billboard.qc
// Source: billboard.glb
$modelname "kart/props/billboard.mdl"
$cdmaterials "models/kart/props/"
$surfaceprop "metal"
$origin 0 0 0 -90  // undo studiomdl's default 90 degree turn, so the prop faces +X
$staticprop  // needed by prop_static; prop_dynamic takes it too

$body body "billboard.smd"
$sequence idle "billboard.smd" fps 1

$texturegroup "skinfamilies"
{
	{ "sponsor_rustline" }
	{ "sponsor_lumpys" }
	{ "sponsor_spillway" }
}

$collisionmodel "billboard_phys.smd"
{
	$mass 800
	$concave
}
