--!strict
-- Condition for Joining the Secret Organization 1 (22560), start script, Doll Left Behind (1063018)
local story = require("lib/evan_story")

if not story.offer(npc, quest, {
	"Psst! I told my master about you. He said you can join our #bsecret organization#k if you fulfill a few requirements!",
	"First, go to the #b#m103000000# Swamp Region#k and eliminate #r150 #o3110100#s#k.",
}, "Will you do it? Then you'll be one step closer to joining us.", "Hmph. My master won't be happy to hear that.") then
	return
end
npc:sayOk("No super secret club until you eliminate #r150 #o3110100#s#k in the #b#m103000000# Swamp Region#k!")
