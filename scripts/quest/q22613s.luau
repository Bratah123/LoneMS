--!strict
-- IF we really do have the same enemy. (22613), start script, Claudine (2159351)
local story = require("lib/evan_story")

if not story.offer(npc, quest, {
	"So you found me out. Yes, I am a member of the #bResistance#k, an organization formed to fight the Black Wings.",
	{ me = "Then we're on the same side! Let's team up!" },
	"Not so fast. I don't trust you yet. If you really are against the Black Wings, prove it.",
}, "Enter #bGelimer's Laboratory#k through the entrance Behind the Mine and bring me #b30 #t4033098#s#k. Will you?", "Then we have nothing more to talk about.") then
	return
end
npc:sayOk("I'll be waiting. And don't get caught.")
