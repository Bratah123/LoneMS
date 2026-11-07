--!strict
-- Jun (2159003) hiding in the hide-and-seek (931000001)
local resistance = require("lib/resistance")

resistance.findHider(npc, user, "exp1", 5, {
	"Eep! You found me.",
	"Eh, I wanted to go further into the wagon, but my head wouldn't fit.",
}, "Did you find Ulrika and Von yet? Von is really, really good at hiding.")
