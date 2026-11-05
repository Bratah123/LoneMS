--!strict
-- Uncomfortable Saddle (22406), start script, Mir (1013000)
local story = require("lib/evan_story")

story.talkQuest(npc, quest, {
	"Master... Ughhh...",
	{ me = "What is it? Are you ill?" },
	"I... I... can't... breathe...",
	{ me = "You can't breathe? Why? What's wrong?! Are you hurt?!" },
	"No, no, that's not it... Ughhhhh...",
	{ me = "What is it then? Tell me!" },
	"The saddle's too tight!",
	{ me = "Huh...?" },
	"Ungh... I can't even move my wings! This saddle is much too small! It doesn't fit me! I don't think I could have you ride on me like this!",
	{ me = "Oh, no... What should we do?" },
}, "I need a new saddle, master! You need to go back to #b#p2060005##k in the #b#m230000000##k and ask him to make another one.")
