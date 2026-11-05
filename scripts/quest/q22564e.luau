--!strict
-- Knowledge about Dragons 3 (22564), end script, Chief Tatamo (2081000) in Leafre
local story = require("lib/evan_story")

story.finish(npc, quest, {
	"So you are the one #p1032001# wrote to me about. And this is... Yes, there is no doubt. This is an #bOnyx Dragon#k!",
	"I have raised many Baby Dragons in my life, but I never thought I would see an Onyx Dragon with my own eyes.",
	"Long ago, the Onyx Dragons lived side by side with humans called #bDragon Masters#k. Then, hundreds of years ago, they vanished. All of them.",
	{ me = "Vanished? Then #p1013000# is... the last one?" },
}, "I cannot say. But treasure him. A bond like yours has not been seen in this world for a very long time.", "You have come a long way. Rest a while, then talk to me again.")
