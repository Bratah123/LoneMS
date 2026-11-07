--!strict
-- Jun (2159000) in Neglected Rocky Mountain (931000000)
local resistance = require("lib/resistance")

resistance.talk(npc, {
	"I'm glad you made it. Safety in numbers, right? I feel like we're being watched... Shouldn't we think about heading back? The grown-ups in town say the mines aren't safe...",
	{ npc = resistance.npc.von, text = "Sheesh, why are you such a scaredy cat? We've come all this way! We should at least do something before we go back.", flip = true },
})
