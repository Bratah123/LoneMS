--!strict
-- Result of the Second Mission (22594), start script, Robeira (2020009) in El Nath: ends in the same talk
local story = require("lib/evan_story")

story.talkQuest(npc, quest, {
	"You want to know about the #m211000001#? Hm. Between you and me, someone has copied the key to its basement.",
	"I suspect #p2022003#, but I have no proof. The basement is guarded for a reason. Something very important is kept down there.",
	{ me = "(The #t4032471# the Black Wings had me deliver... It must have been the copied key.)" },
}, "If you hear anything about that key, come to me at once.")
