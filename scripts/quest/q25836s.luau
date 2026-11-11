--!strict
-- Eskalade Power (25836), start script, quest window: Eskalade explains Soul Recharge
local angelicBuster = require("lib/angelic_buster")

local eskalade = angelicBuster.eskalade(npc)
local player = angelicBuster.player

eskalade:sayNext("Now that you've had a taste, let's talk about how you keep my power flowing. Lending you all this oomph is exhausting, you know.")
eskalade:sayNext("Every time you use one of my attack skills, there's a chance it drains the power behind it. When that happens, the skill goes dark in your #bSoul Battery#k window and you can't use it for a while.")
eskalade:sayNext("So I just... can't attack anymore?", player)
eskalade:sayNext("Of course you can! Keep fighting with your other skills. Each attack that hits gives you a chance to #e#bRecharge#n#k. When it does, every dark skill lights up again, all at once.")
eskalade:sayNext("The more you fight, the more you Recharge. Keep an eye on the Soul Battery window, and press its question mark if your pretty head gets confused.")
if not angelicBuster.completeTalk(quest) then
	return
end
eskalade:sayOk("Got it? Good. Now go prove it. I'll be watching. I'm always watching. From inside your ring.")
