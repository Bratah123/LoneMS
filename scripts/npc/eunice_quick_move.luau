--!strict

type Destination = { fieldId: number, minLevel: number? }

local routes: { { Destination } } = {
	{ { fieldId = 863100000, minLevel = 1 } },
	{ { fieldId = 240010501, minLevel = 15 }, { fieldId = 863000100 } },
	{ { fieldId = 931050800 }, { fieldId = 931050810 }, { fieldId = 931050820 } },
}

local function travel()
	local categories = { "Town maps", "Monster maps", "Mystic Fields", "Bosses" }
	local category = npc:askMenu("Choose a destination category.", categories) + 1
	local destinations = routes[category]
	if not destinations then
		npc:sayOk("Boss travel is currently unavailable.")
		return
	end

	local names = {}
	for _, destination in destinations do
		table.insert(names, fieldName(destination.fieldId))
	end
	local selection = npc:askMenu("Choose a destination.", names) + 1
	local destination = destinations[selection]
	local name = names[selection]
	local minLevel = destination.minLevel
	if not minLevel then
		npc:sayOk(`Travel to {name} is currently unavailable.`)
	elseif user.level < minLevel then
		npc:sayOk(`You must be level {minLevel} to travel to {name}.`)
	elseif npc:askYesNo(`Travel to {name}?`) then
		user:warp(destination.fieldId)
	end
end

local function purchases()
	local services = {
		"Meso shop",
		"Agent W (donation points)",
		"Lilin (cash items)",
		"Cygnus (vote rewards)",
		"Item buffs",
		"Mastery books",
		"Bo (nebulites)",
		"Vega (scrolls)",
		"Fredrick's Store Bank",
	}
	local service = npc:askMenu("Choose a shop or service.", services) + 1
	if service == #services then
		if user.fieldId == 910000000 then
			npc:speaker(9030000):openStoreBank()
		else
			npc:sayOk("Fredrick's Store Bank is in the Free Market Entrance.")
		end
		return
	end
	npc:sayOk(`The {services[service]} service is currently unavailable.`)
end

local services = {
	"#bI want to go somewhere#k",
	"#bI want to buy something#k",
	"#bTrade Golden Maple Leaf#k",
	"#bVote in-game#k",
	"#bView achievements#k",
	"#bView rankings and speed runs#k",
}

local greeting = `Hello #r{user.name}#k! How can I help you today?\r\n`
local service = npc:askMenu(greeting, services) + 1
if service == 1 then
	travel()
elseif service == 2 then
	purchases()
else
	npc:sayOk("That service is currently unavailable.")
end
