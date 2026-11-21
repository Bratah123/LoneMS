--!strict

local lucia = {}

local MAPLE_LEAF = 4001126
local MAX_SCROLLS_PER_TRADE = 100
local MAX_LEAVES_PER_EXP_TRADE = 1000
local EXP_LEAVES_PER_LEVEL = 10000

type Price = { leaves: number, meso: number }
type Group = { label: string, items: { number } }
type Band = { price: Price, groups: { Group } }

local BANDS: { Band } = {
	{
		price = { leaves = 300, meso = 300000 },
		groups = {
			{ label = "Maple equipment", items = { 1012325, 1092030, 1302020, 1342025, 1382009, 1452016, 1462014, 1472030, 1482020, 1492020 } },
		},
	},
	{
		price = { leaves = 500, meso = 500000 },
		groups = {
			{ label = "Maple equipment", items = { 1012326, 1302030, 1332025, 1342026, 1382012, 1412011, 1422014, 1432012, 1442024, 1452022, 1462019, 1472032, 1482021, 1492021 } },
			{ label = "Beryl Maple", items = { 1003242, 1052357, 1072521, 1082314, 1102294, 1132092, 1152060, 1302169, 1312068, 1322099, 1332144, 1362057, 1372096, 1382120, 1402106, 1412067, 1422069, 1432095, 1442132, 1452125, 1462113, 1472136, 1482098, 1492097, 1522065, 1532069 } },
		},
	},
	{
		price = { leaves = 800, meso = 800000 },
		groups = {
			{ label = "Maple equipment", items = { 1092045, 1092046, 1092047, 1302064, 1312032, 1322054, 1332055, 1332056, 1342027, 1372034, 1382039, 1402039, 1412027, 1422029, 1432040, 1442051, 1452045, 1462040, 1472055, 1482022, 1492022 } },
		},
	},
	{
		price = { leaves = 1200, meso = 1200000 },
		groups = {
			{ label = "Crimson Maple", items = { 1003243, 1052358, 1072522, 1082315, 1102295, 1132093, 1152061, 1302170, 1312069, 1322101, 1332145, 1362058, 1372097, 1382121, 1402107, 1412068, 1422070, 1432096, 1442133, 1452126, 1462114, 1472137, 1482099, 1492098, 1522066, 1532070 } },
			{ label = "Maple Pyrope", items = { 1012327, 1122075, 1122077, 1302142, 1312056, 1322084, 1332114, 1342028, 1372071, 1382093, 1402085, 1412055, 1422057, 1432075, 1442104, 1452100, 1462085, 1472111, 1482073, 1492073 } },
			{ label = "Maple Amethysian", items = { 1003529, 1052457, 1072660, 1082430, 1102394, 1112742, 1132151, 1152088, 1212068, 1222063, 1302212, 1312114, 1322154, 1332186, 1362060, 1372131, 1382160, 1402145, 1412102, 1422105, 1432135, 1442173, 1452165, 1462156, 1472177, 1482138, 1492138, 1522068, 1532073, 1542058, 1552058 } },
		},
	},
	{
		price = { leaves = 1800, meso = 1800000 },
		groups = {
			{ label = "Legend Maple", items = { 1003364, 1052405, 1072610, 1082391, 1102322, 1132110, 1152068, 1302192, 1312098, 1322138, 1332168, 1362059, 1372117, 1382142, 1402129, 1412087, 1422089, 1432117, 1442154, 1452147, 1462136, 1472159, 1482120, 1492119, 1522055, 1532059 } },
			{ label = "Grand Maple Amethysian", items = { 1003552, 1052461, 1072666, 1082433, 1102441, 1112743, 1132154, 1152089, 1212069, 1222064, 1302227, 1312116, 1322162, 1332193, 1362067, 1372139, 1382168, 1402151, 1412104, 1422107, 1432138, 1442182, 1452170, 1462159, 1472179, 1482140, 1492152, 1522071, 1532074, 1542059, 1552059 } },
		},
	},
	{
		price = { leaves = 2500, meso = 2500000 },
		groups = {
			{ label = "Maple Super", items = { 1082313, 1122110, 1332143, 1342038, 1372095, 1382119, 1402105, 1442131, 1452124, 1462112, 1472135, 1482097, 1492096 } },
			{ label = "Renegades Maple", items = { 1302200, 1312106, 1322146, 1332177, 1342059, 1362045, 1372126, 1382152, 1402138, 1412094, 1422097, 1432126, 1442164, 1452156, 1462146, 1472168, 1482129, 1492129, 1522063, 1532067 } },
		},
	},
}

type Tier = { price: Price, items: { number }, inputsOnly: { number } }

local PEARL: Tier = {
	price = { leaves = 2500, meso = 2500000 },
	items = { 1003864, 1012377, 1052613, 1102563, 1122253, 1132229, 1212067, 1222062, 1232061, 1242066, 1252065, 1302278, 1312156, 1322206, 1332228, 1362093, 1372180, 1382212, 1402200, 1412138, 1422143, 1432170, 1442226, 1452208, 1462196, 1472217, 1482171, 1492182, 1522097, 1532101, 1542069, 1552069 },
	inputsOnly = { 1212071, 1222066, 1232062, 1242067, 1302279, 1312157, 1322207, 1332229, 1362094, 1372181, 1382213, 1402202, 1412139, 1422144, 1432171, 1442227, 1452209, 1462197, 1472218, 1482172, 1492183, 1522098, 1532102 },
}

local ONYX: Tier = {
	price = { leaves = 5000, meso = 4000000 },
	items = { 1003863, 1012376, 1052612, 1102562, 1113034, 1122252, 1132228, 1212066, 1222061, 1232060, 1242065, 1252064, 1302277, 1312155, 1322205, 1332227, 1352825, 1362092, 1372179, 1382211, 1402199, 1412137, 1422142, 1432169, 1442225, 1452207, 1462195, 1472216, 1482170, 1492181, 1522096, 1532100, 1542070, 1552070 },
	inputsOnly = {},
}

local SAINT: Tier = {
	price = { leaves = 7500, meso = 7500000 },
	items = { 1004172, 1012471, 1052758, 1102691, 1122280, 1212095, 1222089, 1232089, 1242095, 1252092, 1302304, 1312179, 1322230, 1332254, 1342094, 1362115, 1372201, 1382239, 1402229, 1412158, 1422165, 1432194, 1442248, 1452232, 1462219, 1472241, 1482196, 1492205, 1522118, 1532124, 1542107, 1552109 },
	inputsOnly = {},
}

type Scroll = { leaves: number, items: { number } }

local LEGEND_SCROLLS: { Scroll } = {
	{ leaves = 500, items = { 2046040, 2046041, 2046128, 2046277, 2046278, 2046279, 2046280, 2046366, 2046367, 2046368, 2046369 } },
	{ leaves = 250, items = { 2046281, 2046282, 2046283, 2046284, 2046370, 2046371, 2046372, 2046373 } },
}

local function slotOrWeaponType(itemId: number): number
	return itemId // 10000
end

local function withCommas(value: number): string
	local text = tostring(value)
	local result = text:reverse():gsub("(%d%d%d)", "%1,"):reverse()
	return if result:sub(1, 1) == "," then result:sub(2) else result
end

local function choose(speaker: Npc, prompt: string, choices: { string }): number
	return speaker:askMenu(prompt .. "#b", choices) + 1
end

local function itemChoices(items: { number }): { string }
	local choices = {}
	for _, itemId in items do
		table.insert(choices, `#i{itemId}# #t{itemId}#`)
	end
	return choices
end

local function costLines(price: Price, input: number?): string
	local lines = `#i{MAPLE_LEAF}# #b{withCommas(price.leaves)} #t{MAPLE_LEAF}##k\r\n#b{withCommas(price.meso)} mesos#k`
	if input ~= nil then
		lines = `#i{input}# #b1 #t{input}##k\r\n` .. lines
	end
	return lines
end

local function exchange(speaker: Npc, user: User, itemId: number, price: Price, inputs: { number })
	local input: number? = nil
	for _, candidate in inputs do
		if user:hasItem(candidate) then
			input = candidate
			break
		end
	end
	local shownInput = if input ~= nil then input elseif #inputs > 0 then inputs[1] else nil
	local text = `To make #b#t{itemId}##k I need:\r\n{costLines(price, shownInput)}`
	if shownInput ~= nil then
		text ..= `\r\n\r\nI take the first #t{shownInput}# in your Equip inventory, so keep the one you want to save equipped or in storage.`
	end
	if not speaker:askYesNo(text .. "\r\n\r\nShall I make it?") then
		return
	end
	if #inputs > 0 and input == nil then
		speaker:sayOk(`You need #b#t{inputs[1]}##k in your Equip inventory first. An equipped one doesn't count.`)
		return
	end
	if not user:hasItem(MAPLE_LEAF, price.leaves) then
		speaker:sayOk(`You don't have #b{withCommas(price.leaves)} #t{MAPLE_LEAF}##k.`)
		return
	end
	if user.money < price.meso then
		speaker:sayOk(`You don't have #b{withCommas(price.meso)} mesos#k.`)
		return
	end
	local items: { [number]: number } = { [MAPLE_LEAF] = -price.leaves, [itemId] = 1 }
	if input ~= nil then
		items[input] = -1
	end
	if not user:exchange(items, -price.meso) then
		speaker:sayOk("Please make room in your #bEquip#k tab first.")
		return
	end
	speaker:sayOk(`All done! Enjoy your new #b#t{itemId}##k.`)
end

local function band(speaker: Npc, user: User, entry: Band)
	local group = entry.groups[1]
	if #entry.groups > 1 then
		local labels = {}
		for _, candidate in entry.groups do
			table.insert(labels, candidate.label)
		end
		group = entry.groups[choose(speaker, "Which set would you like?\r\n", labels)]
	end
	local prompt = `Each one costs {withCommas(entry.price.leaves)} #t{MAPLE_LEAF}# and {withCommas(entry.price.meso)} mesos.\r\n`
	local itemId = group.items[choose(speaker, prompt, itemChoices(group.items))]
	exchange(speaker, user, itemId, entry.price, {})
end

local function sumPrices(prices: { Price }): Price
	local total = { leaves = 0, meso = 0 }
	for _, price in prices do
		total.leaves += price.leaves
		total.meso += price.meso
	end
	return total
end

-- A slot the lower tier lacks is sold outright at every tier's price
local function tierCraft(speaker: Npc, user: User, tier: Tier, lower: Tier?, lowerTotal: Price)
	local itemId = tier.items[choose(speaker, "Which one would you like?\r\n", itemChoices(tier.items))]
	if lower == nil then
		exchange(speaker, user, itemId, tier.price, {})
		return
	end
	local inputs = {}
	for _, list in { lower.items, lower.inputsOnly } do
		for _, candidate in list do
			if slotOrWeaponType(candidate) == slotOrWeaponType(itemId) then
				table.insert(inputs, candidate)
			end
		end
	end
	if #inputs == 0 then
		exchange(speaker, user, itemId, sumPrices({ lowerTotal, tier.price }), {})
	else
		exchange(speaker, user, itemId, tier.price, inputs)
	end
end

local function legendScrolls(speaker: Npc, user: User)
	local choices = {}
	local prices: { { itemId: number, leaves: number } } = {}
	for _, scroll in LEGEND_SCROLLS do
		for _, itemId in scroll.items do
			table.insert(choices, `#i{itemId}# #t{itemId}# #k({withCommas(scroll.leaves)} leaves)#b`)
			table.insert(prices, { itemId = itemId, leaves = scroll.leaves })
		end
	end
	local picked = prices[choose(speaker, "Which scroll would you like?\r\n", choices)]
	local affordable = math.min(user:itemCount(MAPLE_LEAF) // picked.leaves, MAX_SCROLLS_PER_TRADE)
	if affordable < 1 then
		speaker:sayOk(`You need #b{withCommas(picked.leaves)} #t{MAPLE_LEAF}##k for one #t{picked.itemId}#.`)
		return
	end
	local count = speaker:askNumber(
		`How many #b#t{picked.itemId}##k would you like? Each costs {withCommas(picked.leaves)} #t{MAPLE_LEAF}#.`,
		1,
		1,
		affordable
	)
	local leaves = count * picked.leaves
	if not user:hasItem(MAPLE_LEAF, leaves) then
		speaker:sayOk(`You don't have #b{withCommas(leaves)} #t{MAPLE_LEAF}##k.`)
		return
	end
	if not user:exchange({ [MAPLE_LEAF] = -leaves, [picked.itemId] = count }) then
		speaker:sayOk("Please make room in your #bUse#k tab first.")
		return
	end
	speaker:sayOk(`Here you go: #b{count} #t{picked.itemId}##k.`)
end

local function tradeForExperience(speaker: Npc, user: User)
	local remaining = user:expToLevel(user.level + 1)
	if remaining <= 0 then
		speaker:sayOk("You're already as strong as you can get. I can't give you any more experience.")
		return
	end
	local expPerLeaf = math.max((remaining + user.exp) // EXP_LEAVES_PER_LEVEL, 1)
	local maxLeaves = math.min(user:itemCount(MAPLE_LEAF), MAX_LEAVES_PER_EXP_TRADE)
	if maxLeaves < 1 then
		speaker:sayOk(`Bring me some #b#t{MAPLE_LEAF}##k and I'll trade you experience for them.`)
		return
	end
	local leaves = speaker:askNumber(
		`Each #t{MAPLE_LEAF}# is worth #b{withCommas(expPerLeaf)} EXP#k at your level. How many would you like to trade?`,
		1,
		1,
		maxLeaves
	)
	if not user:hasItem(MAPLE_LEAF, leaves) or user:expToLevel(user.level + 1) <= 0 then
		speaker:sayOk(`You don't have #b{withCommas(leaves)} #t{MAPLE_LEAF}##k.`)
		return
	end
	if not user:exchange({ [MAPLE_LEAF] = -leaves }) then
		speaker:sayOk(`You don't have #b{withCommas(leaves)} #t{MAPLE_LEAF}##k.`)
		return
	end
	if not user:gainExp(leaves * expPerLeaf) then
		user:gainItem(MAPLE_LEAF, leaves)
		speaker:sayOk("I couldn't give you any experience, so here are your leaves back.")
		return
	end
	speaker:sayOk(`Thanks for the leaves! Here's #b{withCommas(leaves * expPerLeaf)} EXP#k.`)
end

function lucia.open(speaker: Npc, user: User)
	local choice = choose(speaker, "What would you like to do?\r\n", {
		"Make level 39- equipments",
		"Make level 40-59 equipments",
		"Make level 60-69 equipments",
		"Make level 70-79 equipments",
		"Make level 80-99 equipments",
		"Make level 100+ equipments",
		"Make Pearl Maple (level 30)",
		"Make Onyx Maple (level 100)",
		"Make Maple Saint (level 100)",
		"Make Legend Maple scrolls",
		"Trade for Experience",
	})
	if choice <= #BANDS then
		band(speaker, user, BANDS[choice])
	elseif choice == 7 then
		tierCraft(speaker, user, PEARL, nil, PEARL.price)
	elseif choice == 8 then
		tierCraft(speaker, user, ONYX, PEARL, PEARL.price)
	elseif choice == 9 then
		tierCraft(speaker, user, SAINT, ONYX, sumPrices({ PEARL.price, ONYX.price }))
	elseif choice == 10 then
		legendScrolls(speaker, user)
	else
		tradeForExperience(speaker, user)
	end
end

return lucia
