// The message of the day in kart mode (CHL2MPTextWindow, client
// hl2mp/ui/hl2mptextwindow.cpp), over the stock TextWindow.res. The text is
// motd.txt, the title the server's hostname; colors and fonts are set in code.
// Proportional, 640x480 units.
"resource/ui/KartMotd.res"
{
	"TextWindow"	// the window: TextWindow.res has renamed it from "info"
	{
		"ControlName"		"CTextWindow"
		"fieldName"			"TextWindow"	// the window: TextWindow.res has renamed it from "info"
		"xpos"				"c-180"
		"ypos"				"80"
		"wide"				"360"
		"tall"				"320"
		"visible"			"0"
		"enabled"			"1"
		"settitlebarvisible"	"0"
	}

	"MessageTitle"
	{
		"ControlName"		"Label"
		"fieldName"			"MessageTitle"
		"xpos"				"0"
		"ypos"				"8"
		"wide"				"360"
		"tall"				"28"
		"visible"			"1"
		"enabled"			"1"
		"labelText"			""
		"textAlignment"		"center"
		"font"				"KartHudMedium"
	}

	"TextMessage"
	{
		"ControlName"		"TextEntry"
		"fieldName"			"TextMessage"
		"xpos"				"24"
		"ypos"				"44"
		"wide"				"312"
		"tall"				"236"
		"visible"			"1"
		"enabled"			"1"
		"textAlignment"		"northwest"
		"textHidden"		"0"
		"editable"			"0"
		"maxchars"			"-1"
		"NumericInputOnly"	"0"
		"font"				"KartHudSmall"
	}

	"HTMLMessage"
	{
		"ControlName"		"HTML"
		"fieldName"			"HTMLMessage"
		"xpos"				"24"
		"ypos"				"44"
		"wide"				"312"
		"tall"				"236"
		"visible"			"1"
		"enabled"			"1"
	}

	"ok"
	{
		"ControlName"		"Button"
		"fieldName"			"ok"
		"xpos"				"130"
		"ypos"				"290"
		"wide"				"100"
		"tall"				"20"
		"visible"			"1"
		"enabled"			"1"
		"labelText"			"#PropertyDialog_OK"
		"textAlignment"		"center"
		"command"			"okay"
		"default"			"1"
	}
}
