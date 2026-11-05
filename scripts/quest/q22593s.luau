--!strict
-- Result of the First Mission (22593), start script, Lisa (2012012) in Orbis: ends in the same talk
local story = require("lib/evan_story")

story.talkQuest(npc, quest, {
	"Oh, a visitor? You look worried. Is something wrong?",
	{ me = "I heard something strange happened to the plants in #m200000000#. Did they suddenly grow?" },
	"Grow? The #bNependeaths#k went wild! They grew so fast they overran everything, and we suffered so much...",
	"If it hadn't been for the help of a certain person, things would have been much worse.",
	{ me = "(The #t4034070#... It wasn't for the crops at all. It only brought harm.)" },
}, "Whoever did this to #m200000000# should be ashamed!")
