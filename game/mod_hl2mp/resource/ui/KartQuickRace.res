// The Quick Race dialog (kart_quick_race; CKartQuickRace, client
// hl2mp/ui/kart_quick_race.cpp). The code fills the track list and the values and
// sets fonts and colors: "Title" and names with "Label" are amber, the rest white.
// Proportional, 640x480 units.
"resource/ui/KartQuickRace.res"
{
	"KartQuickRace"
	{
		"ControlName"		"Frame"
		"fieldName"			"KartQuickRace"
		"xpos"				"c-200"
		"ypos"				"100"
		"wide"				"400"
		"tall"				"272"
		"visible"			"1"
		"enabled"			"1"
		"settitlebarvisible"	"0"
	}

	"Title"
	{
		"ControlName"		"Label"
		"fieldName"			"Title"
		"xpos"				"0"
		"ypos"				"8"
		"wide"				"400"
		"tall"				"28"
		"visible"			"1"
		"enabled"			"1"
		"labelText"			"QUICK RACE"
		"textAlignment"		"center"
	}

	"TrackLabel"
	{
		"ControlName"		"Label"
		"fieldName"			"TrackLabel"
		"xpos"				"20"
		"ypos"				"42"
		"wide"				"150"
		"tall"				"16"
		"visible"			"1"
		"enabled"			"1"
		"labelText"			"TRACK"
		"textAlignment"		"west"
	}

	"TrackList"
	{
		"ControlName"		"SectionedListPanel"
		"fieldName"			"TrackList"
		"xpos"				"20"
		"ypos"				"60"
		"wide"				"150"
		"tall"				"168"
		"visible"			"1"
		"enabled"			"1"
		"linespacing"		"16"
	}

	"NoThumbnail"
	{
		"ControlName"		"Label"
		"fieldName"			"NoThumbnail"
		"xpos"				"188"
		"ypos"				"44"
		"wide"				"192"
		"tall"				"108"
		"visible"			"1"
		"enabled"			"1"
		"labelText"			""
		"textAlignment"		"center"
	}

	"Thumbnail"
	{
		"ControlName"		"ImagePanel"
		"fieldName"			"Thumbnail"
		"xpos"				"188"
		"ypos"				"44"
		"wide"				"192"
		"tall"				"108"
		"visible"			"1"
		"enabled"			"1"
		"scaleImage"		"1"
	}

	"LapsLabel"
	{
		"ControlName"		"Label"
		"fieldName"			"LapsLabel"
		"xpos"				"188"
		"ypos"				"160"
		"wide"				"80"
		"tall"				"18"
		"visible"			"1"
		"enabled"			"1"
		"labelText"			"LAPS"
		"textAlignment"		"west"
	}

	"LapsLess"
	{
		"ControlName"		"Button"
		"fieldName"			"LapsLess"
		"xpos"				"272"
		"ypos"				"160"
		"wide"				"18"
		"tall"				"18"
		"visible"			"1"
		"enabled"			"1"
		"labelText"			"<"
		"textAlignment"		"center"
		"command"			"laps -1"
	}

	"Laps"
	{
		"ControlName"		"Label"
		"fieldName"			"Laps"
		"xpos"				"292"
		"ypos"				"160"
		"wide"				"66"
		"tall"				"18"
		"visible"			"1"
		"enabled"			"1"
		"labelText"			""
		"textAlignment"		"center"
	}

	"LapsMore"
	{
		"ControlName"		"Button"
		"fieldName"			"LapsMore"
		"xpos"				"362"
		"ypos"				"160"
		"wide"				"18"
		"tall"				"18"
		"visible"			"1"
		"enabled"			"1"
		"labelText"			">"
		"textAlignment"		"center"
		"command"			"laps 1"
	}

	"BotsLabel"
	{
		"ControlName"		"Label"
		"fieldName"			"BotsLabel"
		"xpos"				"188"
		"ypos"				"182"
		"wide"				"80"
		"tall"				"18"
		"visible"			"1"
		"enabled"			"1"
		"labelText"			"BOTS"
		"textAlignment"		"west"
	}

	"BotsLess"
	{
		"ControlName"		"Button"
		"fieldName"			"BotsLess"
		"xpos"				"272"
		"ypos"				"182"
		"wide"				"18"
		"tall"				"18"
		"visible"			"1"
		"enabled"			"1"
		"labelText"			"<"
		"textAlignment"		"center"
		"command"			"bots -1"
	}

	"Bots"
	{
		"ControlName"		"Label"
		"fieldName"			"Bots"
		"xpos"				"292"
		"ypos"				"182"
		"wide"				"66"
		"tall"				"18"
		"visible"			"1"
		"enabled"			"1"
		"labelText"			""
		"textAlignment"		"center"
	}

	"BotsMore"
	{
		"ControlName"		"Button"
		"fieldName"			"BotsMore"
		"xpos"				"362"
		"ypos"				"182"
		"wide"				"18"
		"tall"				"18"
		"visible"			"1"
		"enabled"			"1"
		"labelText"			">"
		"textAlignment"		"center"
		"command"			"bots 1"
	}

	"DifficultyLabel"
	{
		"ControlName"		"Label"
		"fieldName"			"DifficultyLabel"
		"xpos"				"188"
		"ypos"				"204"
		"wide"				"80"
		"tall"				"18"
		"visible"			"1"
		"enabled"			"1"
		"labelText"			"DIFFICULTY"
		"textAlignment"		"west"
	}

	"DifficultyLess"
	{
		"ControlName"		"Button"
		"fieldName"			"DifficultyLess"
		"xpos"				"272"
		"ypos"				"204"
		"wide"				"18"
		"tall"				"18"
		"visible"			"1"
		"enabled"			"1"
		"labelText"			"<"
		"textAlignment"		"center"
		"command"			"difficulty -1"
	}

	"Difficulty"
	{
		"ControlName"		"Label"
		"fieldName"			"Difficulty"
		"xpos"				"292"
		"ypos"				"204"
		"wide"				"66"
		"tall"				"18"
		"visible"			"1"
		"enabled"			"1"
		"labelText"			""
		"textAlignment"		"center"
	}

	"DifficultyMore"
	{
		"ControlName"		"Button"
		"fieldName"			"DifficultyMore"
		"xpos"				"362"
		"ypos"				"204"
		"wide"				"18"
		"tall"				"18"
		"visible"			"1"
		"enabled"			"1"
		"labelText"			">"
		"textAlignment"		"center"
		"command"			"difficulty 1"
	}

	"Cancel"
	{
		"ControlName"		"Button"
		"fieldName"			"Cancel"
		"xpos"				"20"
		"ypos"				"236"
		"wide"				"100"
		"tall"				"24"
		"visible"			"1"
		"enabled"			"1"
		"labelText"			"CANCEL"
		"textAlignment"		"center"
		"command"			"cancel"
	}

	"Start"
	{
		"ControlName"		"Button"
		"fieldName"			"Start"
		"xpos"				"280"
		"ypos"				"236"
		"wide"				"100"
		"tall"				"24"
		"visible"			"1"
		"enabled"			"1"
		"labelText"			"START"
		"textAlignment"		"center"
		"command"			"start"
	}
}
