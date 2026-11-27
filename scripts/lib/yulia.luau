--!strict
-- Yulia (9330072): Tinkerer and Escape From Titan exchanges and equipment changes
local yulia = {}

type Slot = { position: number, itemId: number, sn: string, count: number }

type Family = {
	cost: number,
	noun: string,
	step: string,
	topTier: string,
	ladders: { { number } },
	-- Line names for the player's pick of a basic piece; nil rolls the line
	lines: { string }?,
	-- Success chance in percent of each step up, from the tier it starts at
	successPercent: { number },
}

local kEquipTab = 1
-- Of the failures, the percent that drop the piece one tier
local kDegradePercent = 50

-- Yellow, Green, Blue, Red, Black
local tinkerer: Family = {
	cost = 4033667,
	noun = "Tinkerer equipment",
	step = "colour",
	topTier = "Black",
	ladders = {
		{ 1132211, 1132212, 1132213, 1132214, 1132215 },
		{ 1152120, 1152121, 1152122, 1152123, 1152124 },
	},
	successPercent = { 70, 55, 40, 25 },
}

-- Rabbit, Hunting Dog, Hog, Bear, King of Beasts, Rifle / Hunter
local titan: Family = {
	cost = 2433303,
	noun = "Hunter accessory",
	step = "tier",
	topTier = "at the top tier",
	ladders = {
		{ 1162026, 1162027, 1162028, 1162029, 1162030, 1162031 },
		{ 1202133, 1202134, 1202135, 1202136, 1202137, 1202138 },
		{ 1182151, 1182152, 1182153, 1182154, 1182155, 1182156 },
	},
	lines = { "Pocket", "Totem", "Badge" },
	successPercent = { 70, 55, 40, 25, 15 },
}

local function tierOf(family: Family, itemId: number): ({ number }?, number?)
	for _, ladder in family.ladders do
		local tier = table.find(ladder, itemId)
		if tier ~= nil then
			return ladder, tier
		end
	end
	return nil, nil
end

local function basicPiece(npc: Npc, family: Family): number?
	local lines = family.lines
	if lines == nil then
		return family.ladders[math.random(1, #family.ladders)][1]
	end
	local rows: { string } = {}
	for index, line in lines do
		local first = family.ladders[index][1]
		table.insert(rows, `{line}: #v{first}# #t{first}#`)
	end
	local ladder = family.ladders[npc:askMenu("Which one would you like?\r\n#b", rows) + 1]
	return if ladder ~= nil then ladder[1] else nil
end

local function obtain(npc: Npc, user: User, family: Family)
	local cost = family.cost
	if user:itemCount(cost) == 0 then
		npc:sayOk("You need one #t" .. cost .. "#.")
		return
	end
	local piece = basicPiece(npc, family)
	if piece == nil then
		return
	end
	if not user:exchange({ [cost] = -1, [piece] = 1 }) then
		npc:sayOk("Please make room in your Equip tab.")
		return
	end
	log(`[Yulia] {user.name} {cost} -> {piece} (basic)`)
	npc:sayOk("There you go: #v" .. piece .. "# #t" .. piece .. "#.")
end

local function candidates(user: User, family: Family): ({ Slot }, number?)
	local slots: { Slot } = {}
	local top: number? = nil
	for _, slot in user:serviceItems(kEquipTab) do
		local ladder, tier = tierOf(family, slot.itemId)
		if ladder ~= nil and tier ~= nil then
			if tier < #ladder then
				table.insert(slots, slot)
			else
				top = slot.itemId
			end
		end
	end
	return slots, top
end

-- Returns true when the player may be offered another try
local function change(npc: Npc, user: User, family: Family): boolean
	local cost = family.cost
	if user:itemCount(cost) == 0 then
		npc:sayOk("You need one #t" .. cost .. "#.")
		return false
	end
	local slots, top = candidates(user, family)
	if #slots == 0 then
		if top ~= nil then
			npc:sayOk(`Your #t{top}# is already {family.topTier}.`)
		else
			npc:sayOk(`You have no {family.noun} I can work on.`)
		end
		return false
	end
	local rows: { string } = {}
	for _, slot in slots do
		table.insert(rows, `#v{slot.itemId}# #t{slot.itemId}#`)
	end
	local slot = slots[npc:askMenu("Which piece should I work on?\r\n#b", rows) + 1]
	if slot == nil then
		return false
	end
	if not npc:askYesNo(`Changing spends one #t{cost}#. It may move up a {family.step}, drop a {family.step}, or fail and leave it as it is. A changed piece is a new item: potential, scrolls and stars on it are lost. Go ahead?`) then
		return false
	end
	local ladder, tier = tierOf(family, slot.itemId)
	if ladder == nil or tier == nil or tier >= #ladder then
		return false
	end
	local outcome = "kept"
	local result = slot.itemId
	if math.random(1, 100) <= family.successPercent[tier] then
		outcome = "success"
		result = ladder[tier + 1]
	elseif tier > 1 and math.random(1, 100) <= kDegradePercent then
		outcome = "degrade"
		result = ladder[tier - 1]
	end
	local applied = if outcome == "kept"
		then user:exchangeAt(kEquipTab, slot.position, slot.sn, { [cost] = -1 }, true)
		else user:exchangeAt(kEquipTab, slot.position, slot.sn, { [cost] = -1, [result] = 1 })
	if not applied then
		npc:sayOk("I can't work on that piece right now. Check it is still in your bag and not locked, then try again.")
		return false
	end
	log(`[Yulia] {user.name} {slot.itemId} -> {result} ({outcome})`)
	if outcome == "success" then
		npc:sayOk("#v" .. result .. "# #t" .. result .. "#!")
	elseif outcome == "degrade" then
		npc:sayOk("It slipped to #t" .. result .. "#.")
	else
		npc:sayOk("The upgrading failed.")
	end
	if user:itemCount(cost) == 0 or #(candidates(user, family)) == 0 then
		return false
	end
	return npc:askYesNo("Try again?")
end

function yulia.talk(npc: Npc, user: User)
	local choice = npc:askMenu("Hello, I'm Yulia. I can make Tinkerer equipment from a #t" .. tinkerer.cost .. "#, and Hunter accessories from an #t" .. titan.cost .. "#.\r\n#b", {
		"Exchange a Tinkerer's Chest for Tinkerer equipment (basic)",
		"Change Tinkerer equipment for a Tinkerer's Chest (it may upgrade, degrade or fail)",
		"Exchange an Escape From Titan Coupon for a Hunter accessory (basic)",
		"Change a Hunter accessory for an Escape From Titan Coupon (it may upgrade, degrade or fail)",
	})
	local family = if choice < 2 then tinkerer else titan
	if choice % 2 == 0 then
		obtain(npc, user, family)
		return
	end
	while change(npc, user, family) do
	end
end

return yulia
