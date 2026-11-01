--!strict
-- Nebulite Diffuser Fragment (2430691), Item.wz spec script consume_2430691.
-- Its String.wz text: Collect 10 to make an Nebulite Diffuser
local nebuliteDiffuser = 5750001
local fragmentsPerDiffuser = 10

local owned = user:itemCount(item.id)
if owned < fragmentsPerDiffuser then
	npc:sayOk("You need " .. fragmentsPerDiffuser .. " Nebulite Diffuser Fragments to make a #t" .. nebuliteDiffuser .. "#. You have " .. owned .. ".")
	return
end
if not user:exchange({ [item.id] = -fragmentsPerDiffuser, [nebuliteDiffuser] = 1 }) then
	npc:sayOk("Please make sure you have room in your Cash tab.")
	return
end
npc:sayOk("You combined the fragments into a #t" .. nebuliteDiffuser .. "#.")
