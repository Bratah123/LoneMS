--!strict
-- After Shedding 2 (22603), start script, Mir (1013000): a stronger scale becomes the golden Dragon Master medal
local story = require("lib/evan_story")

-- Golden Dragon Master medal, the one 29939 records
local goldenDragonMasterMedal = 1142157

story.giveScale(npc, user, quest, {
	"Master, look. I think I'm really coming into my own with my strength.",
	{ me = "You're right. You look quite imposing. Is this the true strength of an Onyx Dragon?" },
	"It is the strength of an Onyx Dragon as well as the strength of its master. The Onyx Dragon can only grow when its master grows stronger. That means your spirit has grown that much, too, master.",
	"I have another shiny scale that came off when I was shedding. It seems to be even more powerful than the last one I gave you.",
}, goldenDragonMasterMedal, "(You received #p1013000#'s dragon scale. When you touch it, it becomes a golden #i1142157#.)")
