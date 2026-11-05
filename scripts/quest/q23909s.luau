--!strict
-- Who Should We Be Angry At? (23909), start script, Mir (1013000): ends in the same talk
local story = require("lib/evan_story")

story.talkQuest(npc, quest, {
	"They tricked us, master! Everything the Black Wings had us do hurt people!",
	{ me = "Their headquarters is right here in #m310000000#. Should we attack them?" },
	"No... Not just because they belong to the Black Wings. Let's hide who we are and investigate #m310000000# slowly.",
}, "But if #p1013203# comes back... we'll be ready for him!")
