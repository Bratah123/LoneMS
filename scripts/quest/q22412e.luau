--!strict
-- Making a Really Big Saddle (22412), end script, Kenta (2060005): no act teaches 80001318, so this does
local story = require("lib/evan_story")

-- kCommonStage3Dragon, the Monster Rider skill of the grown Onyx Dragon
local stage3DragonMount = 80001318

if story.finish(npc, quest, {
	"You've brought all the materials! And the 60 million mesos as well! I knew it, I really have a good eye for picking out rich people... I mean... Nevermind.",
	"Now, please give the materials to me. I will make your new saddle right away.",
}, "I've made the saddle strong enough to protect the rider from the sharp scales while still being very light. Enjoy your new saddle and please let me know if you lose it!", "You still haven't gathered all the materials for the saddle? Bring me #b300 #t4000232#s#k from the #r#o8140102##k, #b300 pieces of #t4000233##k from the #r#o8140103##k, and #b300 #t4000234#s#k from the #r#o8140101##k. And don't forget the fee of 60 million Mesos.") then
	user:teachSkill(stage3DragonMount, 1, 1)
end
