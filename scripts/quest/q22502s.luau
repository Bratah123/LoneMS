--!strict
-- A Bite of Hay (22502), start script, Gustav (1013103)
local evan = require("lib/evan")
local story = require("lib/evan_story")

if not story.offer(npc, quest, {
	"What does a lizard eat? Hmm, let me think...",
}, "Wouldn't a lizard enjoy a #b#t4032452##k, like a cow? There are a lot of #bHaystacks#k nearby, so try feeding it that.", "Hmm... Maybe that is a bit strange. Let me think about it again.") then
	return
end
npc:sayOk("You can get a #b#t4032452##k by doing a #bnormal attack on a Haystack#k here in the Farm Center. Bring #b3#k of them to your lizard.")
evan.tutorialImage(user, "s30", 12, true)
