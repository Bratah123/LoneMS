--!strict
-- Result of the Third Mission (22595), start script, Marcel (2041004) in Ludibrium: ends in the same talk
local story = require("lib/evan_story")

story.talkQuest(npc, quest, {
	"The #o9300390#? Shh! Keep your voice down!",
	"Please don't tell anyone, but the guard protecting the #m220000000# storage was attacked, and a thief got inside...",
	{ me = "(The Black Wings had me eliminate the #o9300390# so that they could steal from the storage...)" },
}, "Not a word of this to anyone, all right?")
