--!strict
-- Pouch of spirits (2430032), Item.wz spec script blackBag, Hiver (1013203) as speaker: Releasing the Free Spirits (22583)

-- Safe - 1st Entrance, the top of the Sky Terrace where 22583 opens the pouch
local safeEntrance = 922030011

if user.fieldId ~= safeEntrance then
	npc:sayOk("Not here. Climb to the top of the #m922030010# and open the pouch there.")
	return
end
if not user:removeItem(item.id, 1) then
	return
end
npc:sayOk("#b(The spirits burst out of the pouch and fly around the room. Now take care of the #o9300389#!)#k", { playerSpeaks = true })
