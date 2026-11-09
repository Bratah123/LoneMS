--!strict
-- The Chief Knights (20835) start, Neinheart (1102107) in the Tranquil Garden (130030104): a recruit in the Empress's garden
local tutorial = require("lib/cygnus_tutorial")

local by = tutorial.by
local me = tutorial.me
local id = tutorial.npc

tutorial.talk(npc, {
	by(id.neinheart, "Ah, #b#h0##k, isn't it? I am #p1101002#, strategist for our young Empress. You will be seeing much more of me in the future."),
	by(id.neinheart, "Shouldn't you be in training? What urgent matter brings you here, #h0#? Did Kiku send you with dire news?"),
	me("Nah. A bird told me to follow it, and I ended up here!"),
	by(id.hawkeye, "#h0#, are ye sure ye didn't follow me here to collect yer welcome muffins? I'm sorry, but someone ate them."),
	by(id.eckhart, "And they were delicious. But enough chatter, we have work to do, Hawkeye. Let us go."),
	by(id.cygnus, "It was lovely to meet you, #h0#. I sincerely hope that you become a knight of courage and wisdom."),
})
if quest.state == tutorial.kNotStarted and not quest:start() then
	return
end
tutorial.close(npc, by(id.neinheart, "I have my doubts. Not even promoted to Knight-in-Training and already nosing about the Empress's quarters for no good reason. Unacceptable!"))
