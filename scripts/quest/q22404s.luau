--!strict
-- Making a Saddle (22404), start script, Kenta (2060005) in the Aquarium
local story = require("lib/evan_story")

if not story.offer(npc, quest, {
	"Hmm... That is a really strange-looking lizard. It almost looks like a Dragon. Of course I doubt anyone would ride a Dragon! You have a really peculiar mount.",
	"I've only seen people riding birds, pigs, wolves, etc. so I know the saddle sizes of those animals, but I can't even begin to guess at the size of this strange animal. Let me take some measurements.",
	"#b(#p2060005# takes measurements of #p1013000#'s waist, wing span, head size, tail circumference, and more. But why is he measuring the length of his nails? And why is he making him open his mouth?)#k",
}, "Hmm. The size of this animal is so different! You're going to have to #bspecial order a saddle#k. Is that okay with you?", "Come back if you change your mind. Nobody else can make a saddle for that animal.") then
	return
end
npc:sayOk("I will make you a saddle if you bring me #b50 pieces of #t4000592##k, #b1 #t4032474##k, and a #bspecial discounted fee of 10 million Mesos#k.\r\n\r\nYou can get the materials by going up a floor, and then going into the Orange Mushroom house between the Ribbon Pigs.")
