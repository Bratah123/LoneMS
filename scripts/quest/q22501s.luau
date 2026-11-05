--!strict
-- Hungry Baby Dragon (22501), start script, Mir (1013000)
local story = require("lib/evan_story")

if not story.offer(npc, quest, {
	"Oooh... I'm so hungry. I used my energy too soon after being born...",
	{ me = "What do Dragons eat, #p1013000#?" },
	"How should I know? I was just born! You're my master, so you have to find me something to eat.",
}, "Please, master, be a good master and find me something to eat!", "Ugh... My tummy...") then
	return
end
npc:sayOk("Maybe #bDad#k knows what a Dragon eats. He's in the #b#m100030300##k. Let's ask him!")
