--!strict
local purificationTotem = 4000630
local royalMedal = 4310010
local totemsPerMedal = 50

if not user:hasItem(purificationTotem, totemsPerMedal) then
	npc:sayOk("Collect 50 Purification Totems in Lion King's Castle to purify this medal.")
	return
end
if not user:exchange({ [item.id] = -1, [purificationTotem] = -totemsPerMedal, [royalMedal] = 1 }) then
	npc:sayOk("Make room for the Royal Lion King Medal in your Etc inventory.")
end
