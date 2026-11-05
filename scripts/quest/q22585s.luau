--!strict
-- Suspicions about the Secret Organization (22585), start script, Mir (1013000): ends in the same talk
local story = require("lib/evan_story")

story.talkQuest(npc, quest, {
	"Master... Can I tell you something? I have a weird feeling about the Black Wings.",
	{ me = "A weird feeling?" },
	"Why did they want us to release the #t4000594#s in the #m922030010#? And why did we have to defeat the #o9300390#?",
	"And what the #o9300390# said before it disappeared... It's bugging me.",
}, "Let's keep an eye on them, master. #bAre the Black Wings really a good organization?#k")
