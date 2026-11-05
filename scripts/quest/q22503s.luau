--!strict
-- A Bite of Pork (22503), start script, Mir (1013000)
local story = require("lib/evan_story")

if not story.offer(npc, quest, {
	"Bleh... I can still taste that hay. Master, I'm not a cow!",
	{ me = "Then maybe Dragons eat meat. You must be a carnivore." },
	"Meat? What's meat? Is it tasty? #bPark#k? #bPorr#k? I wanna know what that tastes like!",
}, "Will you get me #b10 #t4032453##k from the #r#o1210100#s#k, master?", "Master, I'm so hungry...") then
	return
end
npc:sayOk("The #r#o1210100#s#k at the #b#m100030310##k should have plenty of #b#t4032453##k. Hurry, master!")
