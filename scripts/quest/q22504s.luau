--!strict
-- Tasty Milk 1 (22504), start script, Mir (1013000)
local story = require("lib/evan_story")

if not story.offer(npc, quest, {
	"Uggh... The #t4032453# wasn't for me either. What else is there to eat?",
	{ me = "I'm out of ideas. Maybe there's something I missed." },
}, "Let's ask #bDad#k again, master! He's lived a long time, so he must know something!", "But I'm sooo hungry...") then
	return
end
npc:sayOk("Dad is in the #b#m100030300##k. Hurry, before I shrivel up!")
