--!strict

local catalog = require("lib/eunice/catalog")

local vega = {}

type Slot = { position: number, itemId: number, sn: string, count: number }

local labels = {
	"Use a Platinum Scissors of Karma",
	"Use a Vega's Spell (10%)",
	"Use a Vega's Spell (60%)",
	"Use a Clean Slate",
	"Change Fusion Anvil of equipment (Costs 1,000,000 Cash)",
	"Change gender of equipment (Costs 1,000,000 Cash)",
	"Remove name tag of equipment (only equipments tagged with your own name)",
	"Equip enhance equipment",
	"Restore equipment traces for Cash",
	"Reset an equipment's enhancements",
	"Purchase a 100% Scroll",
}

local actions = { "scissors", "spell10", "spell60", "slate", "anvil", "gender", "owner", "enchant", "restore", "reset", "shop" }

local prices: { [string]: number } = { anvil = 1000000, gender = 1000000, owner = 1000000 }
local statNames = { "Weapon ATT", "Magic ATT", "STR", "DEX", "INT", "LUK", "Weapon DEF", "Magic DEF", "HP", "MP", "Accuracy", "Avoidability", "Jump", "Speed" }

local scrolls = {
	2040000, 2040300, 2040500, 2040700, 2040803, 2041000, 2043000, 2043100, 2043200, 2043300, 2043700,
	2043800, 2044000, 2044100, 2044200, 2044300, 2044400, 2044500, 2044600, 2044700, 2044800, 2044900,
}

local function pick(speaker: Npc, prompt: string, rows: { string }): number?
	if #rows == 0 then
		speaker:sayOk("You have no eligible items in your inventory.")
		return nil
	end
	local first = 1
	local pageSize = 15
	while true do
		local last = math.min(first + pageSize - 1, #rows)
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
		local index = first + speaker:askMenu(prompt .. "\r\n#b", page)
		if index <= last then
			return index
		elseif last < #rows and index == last + 1 then
			first = last + 1
		else
			first -= pageSize
		end
	end
end

local function chooseMaterial(speaker: Npc, user: User, action: string): Slot?
	local rows: { string } = {}
	local slots: { Slot } = {}
	local tab = if action == "anvil" then 1 elseif action == "scissors" then 5 else 2
	for _, slot in user:serviceItems(tab) do
		if action == "anvil" or (action == "scissors" and slot.itemId == 5520001)
			or (action == "enchant" and (slot.itemId == 2049300 or slot.itemId == 2049301))
			or user:vegaScroll(action, slot.itemId) then
			table.insert(rows, string.format("#i%d##t%d# (slot %d)", slot.itemId, slot.itemId, slot.position))
			table.insert(slots, slot)
		end
	end
	local prompt = if action == "anvil" then "Which equipment's appearance would you like to use?"
		elseif action == "scissors" then "Choose your Platinum Scissors of Karma."
		elseif action == "slate" then "Choose your Clean Slate Scroll."
		elseif action == "enchant" then "Choose your equipment enhancement scroll."
		else "I'll help you use my scroll on one of your scroll"
	if action == "scissors" and #rows == 0 then
		return { position = 0, itemId = 0, sn = "", count = 0 }
	end
	local index = pick(speaker, prompt, rows)
	return if index then slots[index] else nil
end

local function buyScroll(speaker: Npc, user: User)
	local price = 1000
	local rows = {}
	for _, itemId in scrolls do
		table.insert(rows, string.format("#i%d##t%d# #r(%d Cash)#b", itemId, itemId, price))
	end
	local index = pick(speaker, "Which scroll would you like?", rows)
	if index then
		catalog.buy(speaker, user, scrolls[index], price, "maplePoint", nil)
	end
end

function vega.open(speaker: Npc, user: User)
	local action = actions[speaker:askMenu("#b", labels) + 1]
	if action == "shop" then
		buyScroll(speaker, user)
		return
	end
	local material: Slot? = nil
	if action == "scissors" or action == "spell10" or action == "spell60" or action == "slate" or action == "anvil" or action == "enchant" then
		material = chooseMaterial(speaker, user, action)
		if material == nil then
			return
		end
		if material.itemId == 0 then
			material = nil
		end
	end
	local materialId = if material then material.itemId else 0
	local rows: { string } = {}
	local slots: { Slot } = {}
	for _, slot in user:serviceItems(1) do
		local resultId = user:vegaEquipOption(action, slot.position, slot.sn, materialId)
		if resultId ~= 0 then
			local row = string.format("#i%d##t%d# (slot %d)", slot.itemId, slot.itemId, slot.position)
			if action == "gender" or action == "anvil" then
				row ..= string.format(" -> #t%d#", resultId)
			end
			table.insert(rows, row)
			table.insert(slots, slot)
		end
	end
	local index = pick(speaker, "Now, pick", rows)
	if index == nil then
		return
	end
	local target = slots[index]
	if action == "enchant" and material then
		local quote = user:vegaEnhanceQuote(target.position, target.sn, materialId, false)
		if not quote then
			speaker:sayOk("The equipment has changed. Choose it again.")
			return
		end
		local fever = false
		if quote.fever then
			fever = speaker:askYesNo("Would you like to increase the success rate of this attempt for additional Cash?")
			if fever then
				quote = user:vegaEnhanceQuote(target.position, target.sn, materialId, true)
				if not quote then
					speaker:sayOk("The equipment has changed. Choose it again.")
					return
				end
			end
		end
		local confirm = string.format("Enhance #t%d# from %d to %d stars?\r\n#t%d# x1, %d mesos and %d Cash.\r\nSuccess: %d%%. Destruction on failure: %d%%.",
			target.itemId, quote.stars, quote.stars + 1, materialId, quote.meso, quote.cash, quote.success, quote.destroy)
		local gains = {}
		for stat, value in quote.gains do
			if value ~= 0 then
				table.insert(gains, string.format("%s %+d", statNames[stat], value))
			end
		end
		if #gains > 0 then
			confirm ..= "\r\n" .. table.concat(gains, ", ")
		end
		if speaker:askYesNo(confirm) then
			speaker:sayOk(user:useVegaService(action, target.position, target.sn, target.itemId, quote.cash, material.position,
				material.sn, materialId, fever, quote.stars, quote.meso))
		end
		return
	end
	local fee = if action == "restore" then user:vegaEquipOption(action, target.position, target.sn, 0)
		elseif action == "scissors" and not material then 5900 else prices[action] or 0
	local details = if action == "reset" then "This removes all enhancement stars. Your scroll upgrades are preserved."
		elseif action == "restore" then "This restores the equipment with zero stars."
		elseif action == "anvil" then "Your appearance item stays in your inventory."
		elseif action == "scissors" and material then "One pair of scissors will be used."
		elseif action == "scissors" then "I can supply the Platinum Scissors of Karma for Cash."
		elseif action == "spell10" or action == "spell60" then "This attempt uses one spell. The scroll can still fail."
		elseif action == "slate" then "The scroll can still fail."
		else ""
	local cost = if fee > 0 then string.format("\r\nCost: #r%d Cash#k.", fee) else ""
	if speaker:askYesNo(string.format("%s\r\n%s%s", rows[index], details, cost)) then
		speaker:sayOk(user:useVegaService(action, target.position, target.sn, target.itemId, fee,
			if material then material.position else nil, if material then material.sn else nil, materialId))
	end
end

return vega
