--!strict
-- Agent of Justice (25825), start script, Eskalade (3000018): job 6510, Agent of Justice and the Purple Soul Ring
local angelicBuster = require("lib/angelic_buster")

local eskalade = angelicBuster.eskalade(npc)
local player = angelicBuster.player
local step = angelicBuster.advancements[quest.id]

eskalade:sayNext("Well, well. Somebody's been working hard, #h0#. You're looking downright fearsome.")
eskalade:sayNext("You bet! This whole hero-of-justice thing is really starting to suit me.", player)
eskalade:sayNext("Haven't you felt it? You and I have been growing closer. Our pact gets a little tighter with every monster you flatten.")
eskalade:sayNext("Um... is that a good thing?", player)
eskalade:sayNext("A good thing? It's the best thing! A hero and her dragon lord, moving and fighting as one.")
eskalade:sayNext("That sounds complicated. And kind of weird. What are you actually trying to say?", player)
eskalade:sayNext("I'm trying to lend you more of my muscle, and you're making it hard! Why don't you ever trust me?")
eskalade:sayNext("Okay, okay. More strength would be nice, I guess.", player)
if not eskalade:askYesNo("I knew a little extra power would win you over. Shall we make our bond stronger?") then
	eskalade:sayOk("What? You were just saying you wanted more power!")
	return
end
if not angelicBuster.advance(eskalade, user, quest, step) then
	return
end
eskalade:sayOk("There we go! Feel that? Now focus, and show the world what an Agent of Justice can do.")
