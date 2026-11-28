--!strict
-- The equipment boxes the reward box gives at levels 30, 60 and 100

local levelBox = {}

-- One id, or { male, female } where the set has a piece per gender
type Piece = number | { number }
type Box = { armor: { Piece }, weapons: { number } }

local FEMALE = 1

local BOXES: { [number]: Box } = {
	-- Lv. 30 Equipment Box: the Blizzard Hero Set, which has no weapon
	[2430803] = {
		armor = { { 1000040, 1001060 }, { 1050169, 1051210 }, 1072447, 1082276, 1102246 },
		weapons = {},
	},
	-- Lv. 60 Equipment Box: Empress's Fine Set, other types a Lv. 60 weapon
	[2430806] = {
		armor = { 1003159, 1052304, 1072476, 1082290 },
		weapons = {
			1302190, 1312086, 1322120, 1402092, 1412085, 1422087, 1432082, 1442152, 1232038, 1542054,
			1372081, 1382197, 1212038, 1552054, 1252043,
			1452108, 1462095, 1522036,
			1332127, 1472119, 1362054, 1242004,
			1482081, 1492082, 1532053, 1222038,
		},
	},
	-- Lv.100 Tempest equipment box: the Tempest Set
	-- 1232050 and 1242049 are Pinnacle. Tempest has no Desperado or Whip Blade
	[2431600] = {
		armor = { 1003561, 1052467, 1072672, 1082438, 1102467, 1132161, 1152099, 1032148 },
		weapons = {
			1302249, 1312136, 1322182, 1402174, 1412123, 1422125, 1432151, 1442203, 1232050, 1542061,
			1372162, 1382193, 1212040, 1552061, 1252045,
			1452190, 1462178, 1522079,
			1332207, 1472198, 1362075, 1242049,
			1482152, 1492163, 1532082, 1222040,
		},
	},
}

local function pickWeapon(npc: Npc, weapons: { number }): number?
	local choices = {}
	for _, weapon in weapons do
		table.insert(choices, `#i{weapon}# #t{weapon}#`)
	end
	table.insert(choices, "I don't need a weapon")
	local picked = npc:askMenu("The box also holds one weapon. Which one does your class use?#b", choices) + 1
	return weapons[picked]
end

function levelBox.open(npc: Npc, user: User, item: Item)
	local boxId = item.id
	local box = BOXES[boxId]
	if box == nil then
		return
	end
	local items: { [number]: number } = { [boxId] = -1 }
	local pieces = 0
	for _, piece in box.armor do
		local itemId = if type(piece) == "number" then piece else piece[if user.gender == FEMALE then 2 else 1]
		items[itemId] = 1
		pieces += 1
	end
	if #box.weapons > 0 then
		local weapon = pickWeapon(npc, box.weapons)
		if weapon ~= nil then
			items[weapon] = 1
			pieces += 1
		end
	end
	if not user:exchange(items) then
		npc:sayOk(`Please free #b{pieces} slots#k in your #bEquip#k tab first.`)
		return
	end
	npc:sayOk(`You open the #b#t{boxId}##k and find {pieces} pieces of equipment inside!`)
end

return levelBox
