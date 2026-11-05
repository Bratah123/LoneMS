--!strict
-- After Shedding 1 (22602), start script, Mir (1013000): the shed scale becomes the Dragon Master medal
local story = require("lib/evan_story")

-- Dragon Master medal, the one 29938 records
local dragonMasterMedal = 1142156

story.giveScale(npc, user, quest, {
	"Master! Look, I've grown some more.",
	{ me = "Oh my! You really grew! Whoa, your voice is even different!" },
	"Yep! I shed my old scales and grew new ones. I guess in human terms, it's like buying new clothes as your body grows?",
	"Anyway, master, take a look at this. It's one of the scales I shed. For some reason, this one's still shiny. I feel like it still carries my strength in it.",
	"Humans don't have horns, scales, or claws like Dragons do, but they can make useful things! That scale will make you that much more powerful, master!",
}, dragonMasterMedal, "(You received #p1013000#'s dragon scale. As you place your hand on the scale, it magically transforms into #i1142156#.)")
