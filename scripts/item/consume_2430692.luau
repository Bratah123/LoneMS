--!strict
-- Nebulite Box (2430692), Item.wz spec script consume_2430692.
-- Its String.wz text: Contains a random Nebulite
local nebulite = user:rollNebuliteBox()
if nebulite == 0 then
	npc:sayOk("The box will not open here.")
	return
end
if not user:exchange({ [item.id] = -1, [nebulite] = 1 }) then
	npc:sayOk("Please make sure you have room in your Install tab.")
	return
end
npc:sayOk("You found #t" .. nebulite .. "# in the box.")
