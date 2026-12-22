// The kart, color and driver selection (kart_select; CKartSelectPanel, client
// hl2mp/ui/kart_select_panel.cpp). The code fills KartList and ColorList with a
// button per kart and per color, and sets fonts and colors.
// Proportional, 640x480 units.
"resource/ui/KartSelect.res"
{
	"KartSelect"
	{
		"ControlName"		"Frame"
		"fieldName"			"KartSelect"
		"xpos"				"c-160"
		"ypos"				"100"
		"wide"				"320"
		"tall"				"262"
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
		"wide"				"320"
		"tall"				"28"
		"visible"			"1"
		"enabled"			"1"
		"labelText"			"KART AND COLOR"
		"textAlignment"		"center"
	}

	"KartLabel"
	{
		"ControlName"		"Label"
		"fieldName"			"KartLabel"
		"xpos"				"24"
		"ypos"				"42"
		"wide"				"272"
		"tall"				"16"
		"visible"			"1"
		"enabled"			"1"
		"labelText"			"KART"
		"textAlignment"		"west"
	}

	"KartList"
	{
		"ControlName"		"EditablePanel"
		"fieldName"			"KartList"
		"xpos"				"24"
		"ypos"				"60"
		"wide"				"272"
		"tall"				"24"
		"visible"			"1"
		"enabled"			"1"
	}

	"ColorLabel"
	{
		"ControlName"		"Label"
		"fieldName"			"ColorLabel"
		"xpos"				"24"
		"ypos"				"92"
		"wide"				"272"
		"tall"				"16"
		"visible"			"1"
		"enabled"			"1"
		"labelText"			"COLOR"
		"textAlignment"		"west"
	}

	"ColorList"
	{
		"ControlName"		"EditablePanel"
		"fieldName"			"ColorList"
		"xpos"				"24"
		"ypos"				"110"
		"wide"				"272"
		"tall"				"28"
		"visible"			"1"
		"enabled"			"1"
	}

	"DriverLabel"
	{
		"ControlName"		"Label"
		"fieldName"			"DriverLabel"
		"xpos"				"24"
		"ypos"				"146"
		"wide"				"272"
		"tall"				"16"
		"visible"			"1"
		"enabled"			"1"
		"labelText"			"DRIVER"
		"textAlignment"		"west"
	}

	"DriverPrev"
	{
		"ControlName"		"Button"
		"fieldName"			"DriverPrev"
		"xpos"				"24"
		"ypos"				"164"
		"wide"				"28"
		"tall"				"24"
		"visible"			"1"
		"enabled"			"1"
		"labelText"			"<"
		"textAlignment"		"center"
		"command"			"driver_prev"
	}

	"DriverName"
	{
		"ControlName"		"Label"
		"fieldName"			"DriverName"
		"xpos"				"56"
		"ypos"				"164"
		"wide"				"208"
		"tall"				"24"
		"visible"			"1"
		"enabled"			"1"
		"labelText"			""
		"textAlignment"		"center"
	}

	"DriverNext"
	{
		"ControlName"		"Button"
		"fieldName"			"DriverNext"
		"xpos"				"268"
		"ypos"				"164"
		"wide"				"28"
		"tall"				"24"
		"visible"			"1"
		"enabled"			"1"
		"labelText"			">"
		"textAlignment"		"center"
		"command"			"driver_next"
	}

	"Hint"
	{
		"ControlName"		"Label"
		"fieldName"			"Hint"
		"xpos"				"24"
		"ypos"				"198"
		"wide"				"272"
		"tall"				"16"
		"visible"			"1"
		"enabled"			"1"
		"labelText"			"A new kart comes with the next race or respawn."
		"textAlignment"		"center"
	}

	"Done"
	{
		"ControlName"		"Button"
		"fieldName"			"Done"
		"xpos"				"110"
		"ypos"				"224"
		"wide"				"100"
		"tall"				"24"
		"visible"			"1"
		"enabled"			"1"
		"labelText"			"DONE"
		"textAlignment"		"center"
		"command"			"done"
	}
}
