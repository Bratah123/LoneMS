--!strict
-- Mercedes (2159480), the Royal Chamber 910150301: 38042, 38043 and 38077
if require("lib/shade_maple").npcTalk(npc, user) then
	return
end
if require("lib/shade_advancement").npcTalk(npc, user) then
	return
end
npc:sayOk("With the Curse of the Black Mage lifted, everything is peachy.")
