--!strict
-- Pink Power Rising (25826), start script, Eskalade (3000018): job 6511, Pink Angel and the Blue Soul Ring
local angelicBuster = require("lib/angelic_buster")

local eskalade = angelicBuster.eskalade(npc)
local player = angelicBuster.player
local step = angelicBuster.advancements[quest.id]

eskalade:sayNext("Eskalade, why is everything I do getting more and more... pink?", player)
eskalade:sayNext("Pink happens to be my favorite color. It means you're getting the hang of my power.")
eskalade:sayNext("Your favorite color is PINK? Of all the dragons out there, I get the one who loves cute stuff?", player)
eskalade:sayNext("Life would be so much easier if you just went along with my magnificent will, you know.")
eskalade:sayNext("So there's really no way to turn the pink off?", player)
eskalade:sayNext("None at all! Learn to love it. It goes with your rosy cheeks. Now, ready to bring our souls in tune again?")
eskalade:sayNext("I guess... It'll make me stronger, right?", player)
eskalade:sayNext("Stronger and pinker! You'll be my very own pink angel.")
eskalade:sayNext("I have a bad feeling about this...", player)
if not eskalade:askYesNo("Heroes make sacrifices! Don't you want to be a real hero?") then
	eskalade:sayOk("Fine, keep your boring colors for now. I'll ask again when you come to your senses.")
	return
end
if not angelicBuster.advance(eskalade, user, quest, step) then
	return
end
eskalade:sayOk("Whoa... I really did get stronger!", player)
