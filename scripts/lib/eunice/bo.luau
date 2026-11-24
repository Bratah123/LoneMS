--!strict

local catalog = require("lib/eunice/catalog")
local bo = {}

type Slot = { position: number, itemId: number, sn: string, count: number }

local grades = { "D", "C", "B", "A", "S" }
local stock = { { 5750000, 7000 }, { 2930000, 20000 }, { 5750001, 3000 } }

local function gradeOf(id: number): number
	return math.floor(id / 1000) - 3060 + 1
end

local function nebulites(user: User, grade: number?): {Slot}
	local items: {Slot} = {}
	for _, slot in user:serviceItems(3) do
		local g = gradeOf(slot.itemId)
		if grades[g] and (grade == nil or grade == g) then
			table.insert(items, slot)
		end
	end
	return items
end

local function selectSlot(speaker: Npc, prompt: string, items: {Slot}): Slot?
	if #items == 0 then
		speaker:sayOk("You have no eligible items in your inventory.")
		return nil
	end
	local first = 1
	while true do
		local last = math.min(first + 14, #items)
		local choices = {}
		for i = first, last do
			local slot = items[i]
			table.insert(choices, `#i{slot.itemId}##t{slot.itemId}# (slot {slot.position}, x{slot.count})`)
		end
		if last < #items then table.insert(choices, "Next page") end
		if first > 1 then table.insert(choices, "Previous page") end
		local index = first + speaker:askMenu(prompt .. "\r\n#b", choices)
		if index <= last then return items[index] end
		first += if last < #items and index == last + 1 then 15 else -15
	end
end

local function total(items: {Slot}): number
	local count = 0
	for _, slot in items do count += slot.count end
	return count
end

local function unchanged(before: {Slot}, after: {Slot}): boolean
	if #before ~= #after then return false end
	for i, slot in before do
		local current = after[i]
		if slot.position ~= current.position or slot.sn ~= current.sn or slot.itemId ~= current.itemId or slot.count ~= current.count then
			return false
		end
	end
	return true
end

local function feeText(user: User, id: number, count: number): string
	local mesos, tickets = user:boFusionFee(id)
	if tickets > 0 then return `{tickets * count} #t4420000#` end
	return `{mesos * count} mesos`
end

local function fuse(speaker: Npc, user: User)
	local choices: {Slot} = {}
	for _, slot in nebulites(user) do
		if gradeOf(slot.itemId) < #grades then table.insert(choices, slot) end
	end
	local a = selectSlot(speaker, "Pick the first nebulite to fuse.", choices)
	if not a then return end
	local others: {Slot} = {}
	for _, slot in choices do
		if gradeOf(slot.itemId) == gradeOf(a.itemId) and (slot.sn ~= a.sn or slot.count >= 2) then
			table.insert(others, slot)
		end
	end
	local b = selectSlot(speaker, "Pick another nebulite of the same grade.", others)
	if not b or not speaker:askYesNo(`Fuse #i{a.itemId}##t{a.itemId}# and #i{b.itemId}##t{b.itemId}# for {feeText(user, a.itemId, 1)}?`) then return end
	local result = user:boFuse(a.position, a.sn, b.position, b.sn)
	speaker:sayOk(if result ~= 0 then `You received #i{result}##t{result}#.` else "Check your nebulites, fusion fee and Set-up inventory space.")
end

local function fuseMultiple(speaker: Npc, user: User)
	local grade = speaker:askMenu("Which grade would you like to fuse?\r\n#b", { "D", "C", "B", "A" }) + 1
	local slots = nebulites(user, grade)
	local pairs = math.min(math.floor(total(slots) / 2), 100)
	if pairs == 0 then
		speaker:sayOk("You need at least two nebulites of that grade.")
		return
	end
	if not speaker:askYesNo(`Fuse {pairs} pairs of grade {grades[grade]} nebulites for {feeText(user, slots[1].itemId, pairs)}? Each completed pair is charged. Fusion stops if the fee or inventory space runs out.`) then return end
	if not unchanged(slots, nebulites(user, grade)) then
		speaker:sayOk("Your nebulites changed. Please choose them again.")
		return
	end
	local index = 1
	local function take(): Slot
		local slot = slots[index]
		slot.count -= 1
		if slot.count == 0 then index += 1 end
		return slot
	end
	local done = 0
	for _ = 1, pairs do
		local a = take()
		local b = take()
		if user:boFuse(a.position, a.sn, b.position, b.sn) == 0 then break end
		done += 1
	end
	speaker:sayOk(`Completed {done} of {pairs} fusions.`)
end

local function showMaplePointLoss(user: User, price: number)
	user:progressMessage(`You have lost {price} Maple Points.`)
end

local function cubeCost(price: number): string
	return if price == 0 then "1 #t5750000# from your Cash inventory" else `{price} Maple Points`
end

local function cube(speaker: Npc, user: User)
	local slot = selectSlot(speaker, "Pick.", nebulites(user))
	if not slot then return end
	local price = user:boCubePrice(slot.itemId)
	if not speaker:askYesNo(`Use {cubeCost(price)} to reroll #i{slot.itemId}##t{slot.itemId}#?`) then return end
	while slot do
		local result, detail = user:boCube(slot.position, slot.sn, price)
		if not result then
			speaker:sayOk(detail)
			return
		end
		if price > 0 then showMaplePointLoss(user, price) end
		price = user:boCubePrice(result.itemId)
		local description = string.gsub(detail, "\\n", "\r\n")
		speaker:sayNext(`Click NEXT to keep cubing!\r\n\r\nCurrent Nebulite: #i{result.itemId}##t{result.itemId}#\r\n{description}\r\n\r\nNext roll: {cubeCost(price)}.`)
		slot = result
	end
end

local function discard(speaker: Npc, user: User)
	local grade = speaker:askMenu("Which grade do you want to remove from your inventory?\r\n#b", grades) + 1
	local slots = nebulites(user, grade)
	local count = total(slots)
	if count == 0 then
		speaker:sayOk("You have no nebulites of that grade.")
		return
	end
	if not speaker:askYesNo(`Permanently destroy all {count} grade {grades[grade]} nebulites in your Set-up inventory?`) then return end
	if not unchanged(slots, nebulites(user, grade)) then
		speaker:sayOk("Your nebulites changed. Please choose them again.")
		return
	end
	local removed = 0
	for _, slot in slots do
		if user:boDiscard(slot.position, slot.sn, slot.count) then removed += slot.count end
	end
	speaker:sayOk(`Removed {removed} nebulites.`)
end

local function socket(speaker: Npc, user: User, diffuse: boolean)
	local neb: Slot? = nil
	if not diffuse then
		neb = selectSlot(speaker, "Which nebulite do you want to mount?", nebulites(user))
		if not neb then return end
	end
	local equips: {Slot} = {}
	for _, slot in user:serviceItems(1) do
		if user:boSocketFits(slot.position, slot.sn, if neb then neb.itemId else nil) then
			table.insert(equips, slot)
		end
	end
	local equip = selectSlot(speaker, "Which equipment would you like to use?", equips)
	if not equip then return end
	if neb then
		if not speaker:askYesNo(`Mount #i{neb.itemId}##t{neb.itemId}# on #i{equip.itemId}##t{equip.itemId}#?`) then return end
		speaker:sayOk(if user:boMount(equip.position, equip.sn, neb.position, neb.sn) then "Your nebulite was mounted." else "Please check the nebulite and equipment again.")
	else
		if not speaker:askYesNo(`Use one #i5750001##t5750001# to destroy the nebulite on #i{equip.itemId}##t{equip.itemId}#?`) then return end
		speaker:sayOk(if user:boDiffuse(equip.position, equip.sn) then "The socket is empty now." else "Please check your equipment and Nebulite Diffuser.")
	end
end

function bo.open(speaker: Npc, user: User)
	local choices = {}
	for _, row in stock do
		table.insert(choices, `#i{row[1]}##t{row[1]}# #r({row[2]} Cash)#b`)
	end
	for _, label in { "Fuse Nebulite.", "Fuse Nebulite. (multiple)", "Use an Alien Cube.", "Remove Nebulites from inventory", "Use a nebulite.", "Remove nebulite from equipment." } do
		table.insert(choices, label)
	end
	local choice = speaker:askMenu("#b", choices) + 1
	if choice <= #stock then
		local row = stock[choice]
		catalog.buy(speaker, user, row[1], row[2], "maplePoint", nil, function(totalPrice)
			showMaplePointLoss(user, totalPrice)
		end)
	elseif choice == 4 then
		fuse(speaker, user)
	elseif choice == 5 then
		fuseMultiple(speaker, user)
	elseif choice == 6 then
		cube(speaker, user)
	elseif choice == 7 then
		discard(speaker, user)
	else
		socket(speaker, user, choice == 9)
	end
end

return bo
