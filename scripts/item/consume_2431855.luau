--!strict
-- First Explorer Gift Box (2431855), Item.wz spec script consume_2431855,
-- from quest 32208
local beginnerRedPotion = 2000013
local beginnerBluePotion = 2000014
local adventureShoes = 1072850
local adventureSuit = 1052646
local potionCount = 50

if not user:exchange({
	[item.id] = -1,
	[beginnerRedPotion] = potionCount,
	[beginnerBluePotion] = potionCount,
	[adventureShoes] = 1,
	[adventureSuit] = 1,
}) then
	npc:sayOk("Please make sure you have room in your Equip and Use tabs.")
	return
end
npc:sayOk("You open the box and find potions and a brand new adventure outfit inside!")
