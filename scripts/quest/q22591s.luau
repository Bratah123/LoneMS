--!strict
-- The Past, Onyx Dragons, Black Mage (22591), start script, Afrien (1205000): accepting shows his memory
local story = require("lib/evan_story")

if not story.offer(npc, quest, {
	"You... You are the one who woke me. A human, with an Onyx Dragon at his side...",
	"I am #p1205000#. Long ago, Onyx Dragons and Dragon Masters lived side by side... until the Black Mage came.",
	"It is too difficult to explain with words. Let me show you my memories instead.",
}, "Close your eyes, Dragon Master, and see the past. Will you?", "When you are ready to know the truth, come back to me.") then
	return
end
user:warp(story.field.afriensMemory)
