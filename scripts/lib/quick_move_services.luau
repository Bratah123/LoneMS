--!strict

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

local function bo(speaker: Npc)
	options(speaker, "", {
		"#i5750000##t5750000# #r(7000 Cash)#b",
		"#i2930000##t2930000# #r(20000 Cash)#b",
		"#i5750001##t5750001# #r(3000 Cash)#b",
		"Fuse Nebulite.",
		"Fuse Nebulite. (multiple)",
		"Use an Alien Cube.",
		"Remove Nebulites from inventory",
		"Use a nebulite.",
		"Remove nebulite from equipment.",
	})
end

local function vega(speaker: Npc)
	options(speaker, "", {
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
	})
end

local function agentW(speaker: Npc)
	local choice = choose(speaker, "", {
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
		options(speaker, "What would you like to trade for?\r\n", {
			"#i1122219##t1122219#",
			"Cash Belt",
			"Cash Pendant",
			"Cash Shoulder",
			"#i1112908##t1112908#",
			"#i1113003##t1113003#",
			"#i1112757##t1112757#",
			"Donor Cap",
			"Pet Item Vac",
			"#i1672007##t1672007#",
			"#i1672027##t1672027#",
			"#i1672040##t1672040#",
			"#i5062010##t5062010#",
			"#i5062090##t5062090#",
			"#i5064300##t5064300#",
			"#i5064400##t5064400#",
			"Clone",
			"#i5220097##t5220097#",
		})
	elseif choice == 7 then
		options(speaker, "", { "Bless", "Teleport", "Hyper Body" })
	elseif choice == 10 then
		options(speaker, "", {
			"30 Days for the character - 400 points",
			"90 Days for the character - 1000 points",
			"Permanent for the character - 2000 points",
			"30 Days for the current world on the account - 1000 points",
			"90 Days for the current world on the account - 2500 points",
			"Permanent for the current world on the account - 5000 points",
		})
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
		bo(speaker)
	elseif id == 2041016 then
		vega(speaker)
	elseif id == 9000032 then
		agentW(speaker)
	end
end

return services
