--!strict

local agentW = require("lib/eunice/agent_w")
local bo = require("lib/eunice/bo")
local vega = require("lib/eunice/vega")
local lucia = require("lib/lucia")

local services = {}

local function choose(speaker: Npc, prompt: string, choices: { string }): number
	return speaker:askMenu(prompt .. "#b", choices) + 1
end

local function unavailable(speaker: Npc)
	speaker:sayOk("This service is currently unavailable.")
end

local function options(speaker: Npc, prompt: string, choices: { string })
	choose(speaker, prompt, choices)
	unavailable(speaker)
end

local function administrator(speaker: Npc, user: User)
	local activeSet = user.monsterBookSetName
	local choice = choose(speaker, "", {
		"Check the drops of a monster.",
		"Check monster stats",
		"Check what drops an item",
		"Check who was first in the map",
		"Remove a familiar",
		`Change Monster Book Set (Current Set: {if activeSet == "" then "None" else activeSet})`,
		"Game options",
		"Manage ignored items",
		"Sell items",
		"Clear 'Buy back' tab",
		"Clear undroppable quest items from inventory",
		"Test if someone is botting (Lie detector)",
	})
	if choice == 7 then
		options(speaker, "", {
			"Toggle visibility of megaphones",
			"Change music",
			"Toggle android visibility",
			"Toggle viewing other's skill effects",
			"Change NX gain display",
			"Toggle fading to black when changing maps",
			"Toggle item drop and loot animations",
			"Set game width and height",
			"Remove custom width and height",
			"Toggle automatically clearing Buy Back tab",
			"Toggle backgrounds",
			"Change current EXP rate",
		})
	elseif choice == 8 then
		options(speaker, "Manage drops you want to ignore when you defeat a monster. Boss drops are excluded.\r\n", {
			"Add an item",
			"Clear all items from the list",
		})
	else
		unavailable(speaker)
	end
end

local function conor(speaker: Npc)
	local choice = choose(speaker, "The Snowdrop events are happening now!\r\n", {
		"Get Snowdrop Coins",
		"Spend Snowdrop Coins",
		"Spend Event Coins",
	})
	if choice == 1 then
		local activities = {
			"Stay online for 30 minutes",
			"Do a non-event quest",
			"Finish Dojo",
			"Give or get one fame",
			"Participate in an event",
			"Finish Monster Park",
			"Finish Azwan",
			"Defeat a boss",
			"Do a Party Quest",
			"Craft an item",
			"Level up",
		}
		local choices = {}
		for _, activity in activities do
			table.insert(choices, activity .. " - #r(Unavailable)#b")
		end
		options(speaker, "Each activity offers three Snowdrop Coins per day. Claims are currently unavailable.\r\n", choices)
	else
		unavailable(speaker)
	end
end

local function dropCashItem(speaker: Npc, user: User)
	local items = user:cashItemSlots()
	if #items == 0 then
		speaker:sayOk("You have no cash items in your inventory to drop.")
		return
	end

	local tabs = { "Equip", "Use", "Set-up", "Etc", "Cash" }
	local pageSize = 15
	local first = 1
	while true do
		local choices = {}
		local last = math.min(first + pageSize - 1, #items)
		for index = first, last do
			local item = items[index]
			table.insert(choices, `#i{item.itemId}##t{item.itemId}# x{item.count} ({tabs[item.tab]} slot {item.position})`)
		end
		if last < #items then
			table.insert(choices, "Next page")
		end
		if first > 1 then
			table.insert(choices, "Previous page")
		end
		local choice = speaker:askMenu("Which cash item would you like to drop?\r\n#b", choices)
		local index = first + choice
		if index <= last then
			local item = items[index]
			if speaker:askYesNo(`Drop #b#t{item.itemId}# x{item.count}#k from {tabs[item.tab]} slot {item.position}? Anyone here can pick it up.`) then
				user:dropCashItem(item.itemId, item.position, item.sn, item.count)
			end
			return
		elseif last < #items and index == last + 1 then
			first = last + 1
		else
			first -= pageSize
		end
	end
end

function services.open(speaker: Npc, user: User)
	local id = speaker.id
	if id == 9000020 then
		dropCashItem(speaker, user)
	elseif id == 9010000 then
		administrator(speaker, user)
	elseif id == 9010038 then
		lucia.open(speaker, user)
	elseif id == 9010040 then
		conor(speaker)
	elseif id == 9201148 then
		speaker:sayNext(`You are currently on channel #r{user.field.channelId + 1}#k.\r\nI'm #p9201148#. There's an #revent#k gathering nearby. Would you like to come along?`)
		unavailable(speaker)
	elseif id == 9000158 then
		options(speaker, "What would you like?\r\n", { "Dark Axe Stump", "Water Thief Monster", "Lorang" })
	elseif id == 9030300 then
		options(speaker, "", { "Enter the Auction House.", "I need help understanding some things." })
	elseif id == 9201182 then
		bo.open(speaker, user)
	elseif id == 2041016 then
		vega.open(speaker, user)
	elseif id == 9000032 then
		agentW.open(speaker, user)
	end
end

return services
