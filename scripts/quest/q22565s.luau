--!strict
-- Never Give Up! (22565), start script, Mir (1013000): ends in the same talk
local story = require("lib/evan_story")

story.talkQuest(npc, quest, {
	"Master... Tatamo said the Onyx Dragons are all gone.",
	{ me = "#p1013000#... Are you okay?" },
	"I'm fine! I mean, I'm here, right? So there could be other Onyx Dragons in this world, just like me!",
	"I'm not giving up. Let's keep searching, master!",
}, "#p1032001# said he'd let us know if he finds out anything more. Let's wait for him!")
