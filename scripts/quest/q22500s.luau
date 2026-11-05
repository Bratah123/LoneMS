--!strict
-- Baby Dragon Awakens (22500), start script, Mir (1013000)
local evan = require("lib/evan")
local story = require("lib/evan_story")

if not story.offer(npc, quest, {
	"Master! You're my master, right? I'm #p1013000#! The first thing I saw when I hatched was you!",
	{ me = "A talking... dragon? You're really a Dragon?!" },
	"Of course I'm a Dragon! We made a pact, remember? You and I are connected now. My skills are your skills. You can use them as much as you want!",
	"I'll show you my abilities! Command me to attack the #r#o1210100#s#k! I'll eliminate #r30#k of them for you right away!",
}, "Well, master? Shall we show those #o1210100#s what we can do?", "Aww... Don't you want to see how strong I am?") then
	return
end
npc:sayOk("Use your skills on the #r#o1210100#s#k, and I'll do the rest. Let's go, master!")
evan.tutorialImage(user, "s29", 11, true)
