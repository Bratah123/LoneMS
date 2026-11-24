--!strict

local catalog = require("lib/eunice/catalog")
local donor = require("lib/eunice/donor")
local styles = require("lib/toh_styles")

local agentW = {}
local day = 1440
local petVacBox = 2432667

type Offer = {
	name: string?,
	id: number?,
	price: number,
	minutes: number?,
	service: string?,
	stat: number?,
	attack: number?,
	slots: number?,
	predecessor: number?,
}

local offers: { Offer } = {
	{ id = 5211046, name = "2x EXP Card (does not stack with VP EXP card)", price = 500, minutes = day },
	{ id = 5211046, name = "2x EXP Card (does not stack with VP EXP card)", price = 2500, minutes = 7 * day },
	{
		id = 5360000,
		name = "2x Drop/Meso Card (does not stack with VP Drop/Meso card)",
		price = 1000,
		minutes = 7 * day,
	},
	{ id = 1122219, name = "Greed Pendant (+20% drop)", price = 500, minutes = 30 * day },
	{ id = 1132183, name = "Cash Belt (+12 all stats, +6 ATT/M.ATT)", price = 1000, stat = 12, attack = 6 },
	{ id = 1122210, name = "Cash Pendant (+12 all stats, +6 ATT/M.ATT)", price = 1000, stat = 12, attack = 6 },
	{ id = 1152101, name = "Cash Shoulder (+12 all stats, +6 ATT/M.ATT)", price = 1000, stat = 12, attack = 6 },
	{ id = 1112908, name = "Aura Ring (+1)", price = 500, stat = 1, attack = 0 },
	{ id = 1112909, name = "Aura Ring (+2)", price = 750, stat = 2, attack = 0 },
	{ id = 1112910, name = "Aura Ring (+5)", price = 1000, stat = 5, attack = 0 },
	{ id = 1113003, name = "Dark Devil Ring", price = 1000, stat = 2, attack = 2 },
	{ id = 1112757, name = "Grin Ring", price = 2000, stat = 12, attack = 6 },
	{ id = 1002666, name = "Donor Cap (+50 all stats, +5 ATT/M.ATT)", price = 250, stat = 50, attack = 5 },
	{ id = petVacBox, name = "Pet Item Vac", service = "pet_vac", price = 180, minutes = 720 },
	{ id = petVacBox, name = "Pet Item Vac", service = "pet_vac", price = 300, minutes = day },
	{ id = petVacBox, name = "Pet Item Vac", service = "pet_vac", price = 700, minutes = 3 * day },
	{ id = petVacBox, name = "Pet Item Vac", service = "pet_vac", price = 1500, minutes = 7 * day },
	{ id = petVacBox, name = "Pet Item Vac", service = "pet_vac", price = 4500, minutes = 30 * day },
	{ id = 1672007, price = 5000, slots = 7 },
	{ id = 1672027, price = 5000, slots = 7, predecessor = 1672007 },
	{ id = 1672040, price = 2500, slots = 9, predecessor = 1672027 },
	{ id = 5062010, price = 80 },
	{ id = 5062090, price = 120 },
	{ id = 5064300, price = 1000 },
	{ id = 5064400, price = 2500 },
	{ id = 2022035, name = "Clone (Maple Cola)", service = "clone", price = 400, minutes = 7 * day },
	{ id = 2022035, name = "Clone (Maple Cola)", service = "clone", price = 1500, minutes = 30 * day },
	{ id = 5220097, price = 1000 },
	{ id = 2431966, price = 750 },
	{ id = 2432153, price = 1250 },
	{ id = 2432354, price = 750 },
	{ id = 2432355, price = 750 },
	{ id = 2432526, price = 1000 },
	{ id = 2432592, price = 1250 },
}
local chairs: { Offer } = {
	{ id = 3010851, price = 1000 },
	{ id = 3010519, price = 1000 },
	{ id = 3010520, price = 1000 },
	{ id = 3010045, price = 1000 },
	{ id = 3010014, price = 1000 },
	{ id = 3010068, price = 1000 },
	{ id = 3010009, price = 1000 },
}

local function choose(speaker: Npc, prompt: string, rows: { string }): number
	local first = 1
	while true do
		local last = math.min(first + 14, #rows)
		local page = {}
		for i = first, last do
			table.insert(page, rows[i])
		end
		if last < #rows then
			table.insert(page, "Next page")
		end
		if first > 1 then
			table.insert(page, "Previous page")
		end
		local selected = first + speaker:askMenu(prompt .. "\r\n#b", page)
		if selected <= last then
			return selected
		end
		first = if last < #rows and selected == last + 1 then last + 1 else first - 15
	end
end

local function purchaseResult(speaker: Npc, success: boolean)
	speaker:sayOk(
		if success
			then "Here you go!"
			else "The purchase could not be completed. Please check your points, equipment and inventory."
	)
end

type EquipChoice = { itemId: number, position: number, sn: string, cost: number }

local function pickEquip(speaker: Npc, user: User, predecessor: number?): EquipChoice?
	local items = user:donorEquipSlots(predecessor)
	if #items == 0 then
		speaker:sayOk(
			if predecessor
				then `Please put a permanent #t{predecessor}# in your Equip inventory first.`
				else "You need an unequipped item with no slots remaining, two hammers applied, and fewer than five donor slots."
		)
		return nil
	end
	local rows = {}
	for _, item in items do
		local cost = if predecessor then "" else ` - {item.cost} points`
		table.insert(rows, `#i{item.itemId}##t{item.itemId}# (slot {item.position}){cost}`)
	end
	return items[choose(speaker, "Select your equipment.", rows)]
end

local function buy(speaker: Npc, user: User, rows: { Offer })
	local labels = {}
	for _, row in rows do
		local itemId = row.id
		local name = row.name or `#t{itemId}#`
		local icon = if itemId then `#i{itemId}#` else ""
		local minutes = row.minutes or 0
		local period = if minutes == 720 then " (12 hours)" elseif minutes > 0 then ` ({minutes / day} days)` else ""
		table.insert(labels, `{icon}{name}{period} - #r{row.price} points#b`)
	end
	local row = rows[choose(speaker, "Alright, I can trade these items", labels)]
	local id = row.id
	if row.service then
		local petVac = row.service == "pet_vac"
		local prompt = if petVac
			then `Rent or extend a #t{petVacBox}# for {row.price} points? Double-click the box in your Use inventory to turn Pet Item Vac on or off.`
			elseif row.service == "clone" then `Rent or extend your Clone for {row.price} points? Double-click the Maple Cola in your Use inventory to summon or dismiss it.`
			else `Activate or extend {row.name} for {row.price} points?`
		if speaker:askYesNo(prompt) then
			local success = user:buyDonorService(row.service, "character", row.price, row.minutes)
			if success then
				user:refreshDonorBenefits()
			end
			if petVac then
				speaker:sayOk(
					if success
						then "Your Tester Support Box is ready. Double-click it in your Use inventory to turn Pet Item Vac on. Double-click it again to turn it off."
						else "Check your points and make room in your Use inventory. A permanent Tester Support Box already grants Pet Item Vac."
				)
			elseif row.service == "clone" then
				speaker:sayOk(if success then "Your Maple Cola is ready. Double-click the can marked Clone Soda in your Use inventory to summon or dismiss your clone." else "Check your donation points and leave a free Use slot for a new rental can.")
			else
				purchaseResult(speaker, success)
			end
		end
	elseif id and (row.stat or row.slots) then
		local pos, sn = 0, ""
		if row.predecessor then
			local item = pickEquip(speaker, user, row.predecessor)
			if not item then
				return
			end
			pos, sn = item.position, item.sn
		end
		local text = if row.predecessor
			then `Upgrade your heart in slot {pos} to #t{id}#, retaining its enhancements, for {row.price} points?`
			else `Buy {row.name or `#t{id}#`} for {row.price} points?`
		if speaker:askYesNo(text) then
			purchaseResult(
				speaker,
				user:buyDonorEquip(id, row.price, row.stat or 0, row.attack or 0, row.slots, row.predecessor, pos, sn)
			)
		end
	elseif id then
		catalog.buy(speaker, user, id, row.price, "donationPoint", row.minutes)
	end
end

local function royalHair(speaker: Npc, user: User, scope: string, cost: number)
	if not user:hasDonorService("royal_hair", scope) and not user:hasDonorService("royal_hair", "account") then
		if not speaker:askYesNo(`Unlock Royal Hair for your {scope} for {cost} points?`) then
			return
		end
		if not user:buyDonorService("royal_hair", scope, cost) then
			purchaseResult(speaker, false)
			return
		end
	end
	local pages: { { number } } = if user.gender == 1 then styles.femaleHair else styles.maleHair
	local labels = {}
	for i in pages do
		table.insert(labels, `Royal hairstyles - page {i}`)
	end
	local page = pages[choose(speaker, "Choose a hairstyle collection.", labels)]
	local candidates = {}
	for _, base in page do
		table.insert(candidates, base + user.hair % 10)
	end
	candidates = user:validLooks(candidates)
	if #candidates > 0 then
		user:setHair(speaker:askAvatar("Choose your new hairstyle!", candidates))
	end
end

type KeyGroup = { name: string, keys: { { code: number, label: string } } }

-- Scan codes of the key map, as CFuncKeyMappedMan stores them
local keyGroups: { KeyGroup } = {
	{
		name = "F1 - F12",
		keys = {
			{ code = 59, label = "F1" },
			{ code = 60, label = "F2" },
			{ code = 61, label = "F3" },
			{ code = 62, label = "F4" },
			{ code = 63, label = "F5" },
			{ code = 64, label = "F6" },
			{ code = 65, label = "F7" },
			{ code = 66, label = "F8" },
			{ code = 67, label = "F9" },
			{ code = 68, label = "F10" },
			{ code = 87, label = "F11" },
			{ code = 88, label = "F12" },
		},
	},
	{
		name = "Number row",
		keys = {
			{ code = 41, label = "`" },
			{ code = 2, label = "1" },
			{ code = 3, label = "2" },
			{ code = 4, label = "3" },
			{ code = 5, label = "4" },
			{ code = 6, label = "5" },
			{ code = 7, label = "6" },
			{ code = 8, label = "7" },
			{ code = 9, label = "8" },
			{ code = 10, label = "9" },
			{ code = 11, label = "0" },
			{ code = 12, label = "-" },
			{ code = 13, label = "=" },
		},
	},
	{
		name = "Q - ]",
		keys = {
			{ code = 16, label = "Q" },
			{ code = 17, label = "W" },
			{ code = 18, label = "E" },
			{ code = 19, label = "R" },
			{ code = 20, label = "T" },
			{ code = 21, label = "Y" },
			{ code = 22, label = "U" },
			{ code = 23, label = "I" },
			{ code = 24, label = "O" },
			{ code = 25, label = "P" },
			{ code = 26, label = "[" },
			{ code = 27, label = "]" },
			{ code = 43, label = "\\" },
		},
	},
	{
		name = "A - '",
		keys = {
			{ code = 30, label = "A" },
			{ code = 31, label = "S" },
			{ code = 32, label = "D" },
			{ code = 33, label = "F" },
			{ code = 34, label = "G" },
			{ code = 35, label = "H" },
			{ code = 36, label = "J" },
			{ code = 37, label = "K" },
			{ code = 38, label = "L" },
			{ code = 39, label = ";" },
			{ code = 40, label = "'" },
		},
	},
	{
		name = "Z - /",
		keys = {
			{ code = 44, label = "Z" },
			{ code = 45, label = "X" },
			{ code = 46, label = "C" },
			{ code = 47, label = "V" },
			{ code = 48, label = "B" },
			{ code = 49, label = "N" },
			{ code = 50, label = "M" },
			{ code = 51, label = "," },
			{ code = 52, label = "." },
			{ code = 53, label = "/" },
		},
	},
	{
		name = "Shift, Ctrl, Alt and Space",
		keys = {
			{ code = 42, label = "Shift" },
			{ code = 29, label = "Ctrl" },
			{ code = 56, label = "Alt" },
			{ code = 57, label = "Space" },
		},
	},
	{
		name = "Insert, Home, Page Up, Delete, End and Page Down",
		keys = {
			{ code = 82, label = "Insert" },
			{ code = 71, label = "Home" },
			{ code = 73, label = "Page Up" },
			{ code = 83, label = "Delete" },
			{ code = 79, label = "End" },
			{ code = 81, label = "Page Down" },
		},
	},
}

local function bindSkillKey(speaker: Npc, user: User, service: string, name: string, intro: string?)
	local prompt = `{intro or ""}Which key should #b{name}#k go on?`
	local groups = {}
	for _, group in keyGroups do
		table.insert(groups, group.name)
	end
	local group = keyGroups[choose(speaker, prompt, groups)]
	local rows = {}
	for _, key in group.keys do
		table.insert(rows, if user:funcKeyFree(key.code) then `{key.label} (free)` else `{key.label} (in use)`)
	end
	local key = group.keys[choose(speaker, prompt, rows)]
	if
		not user:funcKeyFree(key.code)
		and not speaker:askYesNo(`#b{key.label}#k is already in use. Replace it with {name}?`)
	then
		return
	end
	speaker:sayOk(
		if user:bindDonorSkill(service, key.code)
			then `{name} is now on #b{key.label}#k. If the key does not show it, change channels.`
			else "The skill could not be placed on that key."
	)
end

local function skills(speaker: Npc, user: User)
	local names = { "Bless", "Teleport", "Hyper Body" }
	local keys = { "donor_bless", "donor_teleport", "donor_hyper_body" }
	local cost = 500
	local pick = choose(speaker, "Choose a skill to learn permanently on this character.", names)
	local key = keys[pick]
	local memory = user:donorSkillMemory(key)
	if memory ~= "" and memory ~= "prepare" then
		speaker:sayOk(memory)
		return
	end
	if user:hasDonorService(key, "character") then
		if memory == "prepare" and speaker:askYesNo("Prepare your Teleport in an unused Impeccable Memory slot?") then
			local result = user:donorSkillMemory(key, true)
			speaker:sayOk(if result == "" then "Teleport is ready in Impeccable Memory." else result)
		elseif speaker:askYesNo(`This character already knows {names[pick]}. Put it on a key?`) then
			bindSkillKey(speaker, user, key, names[pick])
		end
		return
	end
	local memoryNotice = if memory == "prepare" then " Teleport will use a free slot in Impeccable Memory." else ""
	if speaker:askYesNo(`Learn level 1 of {names[pick]} permanently for {cost} donation points?{memoryNotice}`) then
		if not user:buyDonorService(key, "character", cost) then
			purchaseResult(speaker, false)
		elseif memory == "prepare" then
			speaker:sayOk(`You learned {names[pick]}.`)
		else
			bindSkillKey(speaker, user, key, names[pick], `You learned {names[pick]}! `)
		end
	end
end

local function pendant(speaker: Npc, user: User)
	local rows = {
		"30 Days for the character - 400 points",
		"90 Days for the character - 1000 points",
		"Permanent for the character - 2000 points",
		"30 Days for the current world on the account - 1000 points",
		"90 Days for the current world on the account - 2500 points",
		"Permanent for the current world on the account - 5000 points",
	}
	local prices = { 400, 1000, 2000, 1000, 2500, 5000 }
	local days = { 30, 90, 0, 30, 90, 0 }
	local i = choose(speaker, "Additional Pendant Slot", rows)
	if speaker:askYesNo(rows[i] .. "?") then
		local ok =
			user:buyDonorService("pendant_slot", if i <= 3 then "character" else "world", prices[i], days[i] * day)
		speaker:sayOk(
			if ok
				then "Your second pendant slot is unlocked. Change channels or log in again to refresh the slot."
				else "Please check your points and existing pendant slot access."
		)
	end
end

local function transfer(speaker: Npc, user: User)
	local worlds = user:donationWorlds()
	if #worlds == 0 or user.donationPoint < 1 then
		speaker:sayOk("You need donation points and a character in another world to send points.")
		return
	end
	local labels = {}
	for _, world in worlds do
		table.insert(labels, world.name)
	end
	local world = worlds[choose(speaker, "Choose the destination world.", labels)]
	local amount = speaker:askNumber("How many points would you like to send?", 1, 1, user.donationPoint)
	if speaker:askYesNo(`Send {amount} points to {world.name}?`) then
		purchaseResult(speaker, user:transferDonationPoints(world.id, amount))
	end
end

local function tradeToken(speaker: Npc, user: User, choice: number)
	local id = if choice <= 12 then 4310008 else 3993003
	local price = if choice <= 12 then 100 else 1000
	if choice == 12 or choice == 14 then
		catalog.buy(speaker, user, id, price, "donationPoint")
		return
	end
	local maximum = math.min(100, user:itemCount(id), math.floor((2147483647 - user.donationPoint) / price))
	if maximum < 1 then
		speaker:sayOk(`You need a #t{id}# and room in your point balance.`)
		return
	end
	local count = speaker:askNumber(
		`How many #t{id}# would you like to exchange for {price} donation points each?`,
		1,
		1,
		maximum
	)
	purchaseResult(
		speaker,
		count >= 1 and count <= maximum and user:exchange({ [id] = -count }, 0, nil, { donationPoint = count * price })
	)
end

function agentW.open(speaker: Npc, user: User)
	user:refreshDonorBenefits()
	local choice = choose(speaker, `You have #r{user.donationPoint}#k donation points.`, {
		"Trade points for items",
		"Send points to another world",
		"Give a slot to an existing equipment",
		"Trade points for chairs",
		"Royal Hair (1200 points) (one-time purchase, character)",
		"Royal Hair (3000 points) (one-time purchase, whole account)",
		"Trade skills for points (one-time purchase, character)",
		"Trade passive buffs for points (world-wide one-time purchase, account)",
		"Change name for 1000 points",
		"Additional Pendant Slot",
		"Trade Moonlight Coins for points(100)",
		"Trade points(100) for Moonlight Coins",
		"Trade Red Luck Sacks for points(1000)",
		"Trade points(1000) for Red Luck Sacks",
	})
	if choice == 1 then
		buy(speaker, user, offers)
	elseif choice == 2 then
		transfer(speaker, user)
	elseif choice == 3 then
		local item = pickEquip(speaker, user, nil)
		if
			item
			and speaker:askYesNo(
				`Add one upgrade slot to #t{item.itemId}# in slot {item.position} for {item.cost} points?`
			)
		then
			purchaseResult(speaker, user:addDonorSlot(item.position, item.sn, item.cost))
		end
	elseif choice == 4 then
		buy(speaker, user, chairs)
	elseif choice == 5 or choice == 6 then
		royalHair(speaker, user, if choice == 5 then "character" else "account", if choice == 5 then 1200 else 3000)
	elseif choice == 7 then
		skills(speaker, user)
	elseif choice == 8 then
		donor.passives(speaker, user)
	elseif choice == 9 then
		local name = speaker:askText("What would you like your new name to be?", "", 4, 12)
		if
			speaker:askYesNo(
				`Change your name to {name} for 1000 points? You will be logged out. If the name is taken, you keep your name and points.`
			)
		then
			user:rename(name, 1000)
		end
	elseif choice == 10 then
		pendant(speaker, user)
	else
		tradeToken(speaker, user, choice)
	end
end

return agentW
