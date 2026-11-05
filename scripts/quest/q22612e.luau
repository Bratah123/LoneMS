--!strict
-- Claudine, Lady of Mystery (22612), end script, Claudine (2152004) in Edelstein
local story = require("lib/evan_story")

story.finish(npc, quest, {
	"Hm? A woman in the Mine who looked like me? I'm just a doctor, I'm afraid. You must have mistaken me for someone else.",
	{ me = "(She's acting like she doesn't know anything. Something fishy is going on...)" },
}, "If you're not sick, I have patients waiting. Maybe we can talk somewhere quieter later... in #m310000000# Park 3.", "Is there something you need?")
