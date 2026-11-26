--!strict
-- Yulia (9330072): Tinkerer's Chest exchanges and Tinkerer equipment changes
local yulia = {}

type Slot = { position: number, itemId: number, sn: string, count: number }

local kChest = 4033667
local kEquipTab = 1

-- Yellow, Green, Blue, Red, Black
local kLadders: { { number } } = {
	{ 1132211, 1132212, 1132213, 1132214, 1132215 },
	{ 1152120, 1152121, 1152122, 1152123, 1152124 },
}

local kBasic = { 1132211, 1152120 }

-- Success chance in percent of each step up, from the tier it starts at
local kSuccessPercent = { 70, 55, 40, 25 }
-- Of the failures, the percent that drop the piece one tier
local kDegradePercent = 50

local function tierOf(itemId: number): ({ number }?, number?)
	for _, ladder in kLadders do
		local tier = table.find(ladder, itemId)
		if tier ~= nil then
			return ladder, tier
		end
	end
	return nil, nil
end

local function obtain(npc: Npc, user: User)
	if user:itemCount(kChest) == 0 then
		npc:sayOk("You need a #t" .. kChest .. "#.")
		return
	end
	local piece = kBasic[math.random(1, #kBasic)]
	if not user:exchange({ [kChest] = -1, [piece] = 1 }) then
		npc:sayOk("Please make room in your Equip tab.")
		return
	end
	log(`[Yulia] {user.name} chest -> {piece} (basic)`)
	npc:sayOk("There you go: #v" .. piece .. "# #t" .. piece .. "#.")
end

local function candidates(user: User): ({ Slot }, number?)
	local slots: { Slot } = {}
	local black: number? = nil
	for _, slot in user:serviceItems(kEquipTab) do
		local ladder, tier = tierOf(slot.itemId)
		if ladder ~= nil and tier ~= nil then
			if tier < #ladder then
				table.insert(slots, slot)
			else
				black = slot.itemId
			end
		end
	end
	return slots, black
end

-- Returns true when the player may be offered another try
local function change(npc: Npc, user: User): boolean
	if user:itemCount(kChest) == 0 then
		npc:sayOk("You need a #t" .. kChest .. "#.")
		return false
	end
	local slots, black = candidates(user)
	if #slots == 0 then
		if black ~= nil then
			npc:sayOk("Your #t" .. black .. "# is already Black.")
		else
			npc:sayOk("You have no Tinkerer equipment I can work on.")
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
	if not npc:askYesNo("Changing spends one #t" .. kChest .. "#. It may move up a colour, drop a colour, or fail and leave it as it is. A changed piece is a new item: potential, scrolls and stars on it are lost. Go ahead?") then
		return false
	end
	local ladder, tier = tierOf(slot.itemId)
	if ladder == nil or tier == nil or tier >= #ladder then
		return false
	end
	local outcome = "kept"
	local result = slot.itemId
	if math.random(1, 100) <= kSuccessPercent[tier] then
		outcome = "success"
		result = ladder[tier + 1]
	elseif tier > 1 and math.random(1, 100) <= kDegradePercent then
		outcome = "degrade"
		result = ladder[tier - 1]
	end
	local applied = if outcome == "kept"
		then user:exchangeAt(kEquipTab, slot.position, slot.sn, { [kChest] = -1 }, true)
		else user:exchangeAt(kEquipTab, slot.position, slot.sn, { [kChest] = -1, [result] = 1 })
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
	if user:itemCount(kChest) == 0 or #(candidates(user)) == 0 then
		return false
	end
	return npc:askYesNo("Try again?")
end

function yulia.talk(npc: Npc, user: User)
	local choice = npc:askMenu("Hello, I'm Yulia. I can make Tinkerer equipment from a #t" .. kChest .. "#.\r\n#b", {
		"Exchange a Tinkerer's Chest for Tinkerer equipment (basic)",
		"Change Tinkerer equipment for a Tinkerer's Chest (it may upgrade, degrade or fail)",
	})
	if choice == 0 then
		obtain(npc, user)
		return
	end
	while change(npc, user) do
	end
end

return yulia
