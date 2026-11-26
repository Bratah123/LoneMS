--!strict
-- Matada (2085000), Crimson Sky Dock: the flying ship to the Crimson Sky and the Soaring skill
local dragonRider = require("lib/dragon_rider")

local choice = npc:askMenu("Hey there! I'm Matada. Ask me anything about the Crimson Sky.", {
	"What is the Crimson Sky?",
	"How do I learn to fly?",
})
if choice == 0 then
	npc:sayNext(
		"The Dragon Rider has made his nest high in the Crimson Sky. A party of #b3 to 6 adventurers of level 120 or above#k can chase him there through the #bCrimson Sky Doorway#k above us."
	)
	npc:sayOk(
		"You'll fly across two skies full of Hawks and Wyverns, beat Dragonoir at the edge of the sky, dodge the traps of the Nest Entrance and face the Dragon Rider himself, all within 20 minutes. Everyone in your party needs #bSoaring#k."
	)
elseif choice == 1 then
	if dragonRider.hasSoaring(user) then
		npc:sayOk("You already know Soaring. Use it here in the Crimson Sky.")
		return
	end
	npc:sayOk(
		"You can't fly on your own. Ask Chief #bTatamo#k in Leafre about the Dragon Rider, then come and see me. With the #bDragon Moss Extract#k I can make you a potion for flying."
	)
end
