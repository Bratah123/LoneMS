--!strict

local kritias = require("lib/kritias")
local mirror = require("lib/dimensional_mirror")

local eunice = {}

type Destination = number | string
type Route = {
	name: string,
	destinations: { Destination },
	choices: { string },
	pick: ((User, Npc) -> ())?,
}

local unknownWormholeEntrance = " "

local towns: { Destination } = {
	300000000, 680000000, 230000000, 910001000, 260000000, 541000000, 540000000,
	970020000, 211060010, 130000200, 863100000, 683010000, 310000000, 211000000,
	101072000, 101000000, 101050000, 130000000, 820000000, 223000000, 410000000,
	141000000, 120040000, 209000000, 101000200, 682000000, 401000000, 100000000,
	271010000, 251000000, 744000000, 551000000, 103000000, 103040000, 222000000,
	241000000, 101000101, 240000000, 104000000, 220000000, 150000000, 261000000,
	910028000, 910027000, 807000000, 250000000, 106020000, 800000000, 600000000,
	120000000, 221000000, 200000000, 800040000, 400000000, 102000000, 744000020,
	140000000, 910022000, 200100000, 865000000, 801000000, 105000000, 950000200,
	866190000, 693000020, 240070000, 103050100, 270000000, 550000000, 273000000,
	860000000, 230050000, 320000000,
}

local monsterMaps: { Destination } = {
	unknownWormholeEntrance, 251010100, 240070300, 800020110, 610040000, 103020100, 271030320,
	102030400, 401010100, 270030000, 105020400, 540000100, 682010203, 682010202,
	682010201, 200080000, 240090200, 860000032, 211060000, 860000012, 400010300,
	310030200, 400010400, 240030000, 240040500, 551030100, 102040300, 211061000,
	105030500, 401020400, 211041100, 241000215, 241000221, 240010501, 252010200,
	270020000, 910170100, 106030700, 541010000, 541010050, 120041100, 910160100,
	100040300, 101030100, 102020500, 271030600, 610030010, 863000100, 211040200,
	102040000, 240093100, 271030400, 271030500, 910180100, 261020200, 261020300,
	272000300, 103020320, 682010200, 102040301, 541000300, 241000200, 106030300,
	310040400, 801040001, 220050300, 251010402, 102040200, 120000400, 310040300,
	252020700, 260020600, 271030102, 310030110, 211040600, 105010000, 240010700,
	220011000, 120041600, 241000210, 241000220, 200010300, 310030310, 240091300,
	105030100, 272010000, 260020610, 200010100, 910028600, 220020600, 706041000,
	706041005, 273050000, 231040400, 401050000, 541020000, 220060201, 502010010,
	240010000, 860000001, 102030000, 600020300,
}

local mysticFields: { Destination } = { 931050800, 931050810, 931050820 }

type BossRow = {
	name: string,
	field: number,
	portal: (number | string)?,
	-- A Dimensional Mirror hub, so its exit returns to where Eunice was used
	hub: string?,
	-- The boss's fight is not built yet
	closed: boolean?,
}

-- The ElliniaMS boss compendium's order, then bosses other ElliniaMS sources name
local compendiumBosses: { BossRow } = {
	{ name = "Zakum", field = 211042300, portal = "ps00" },
	{ name = "Horntail", field = 240050400 },
	{ name = "Von Leon", field = 211070000 },
	{ name = "Pink Bean", field = 270050000 },
	{ name = "Arkarium", field = 272020110 },
	{ name = "Hilla", field = 262030000 },
	{ name = "Cygnus", field = 271040000 },
	{ name = "Magnus", field = 401060000 },
	{ name = "Easy Magnus", field = 401060399 },
	{ name = "Mori Ranmaru", field = 211041700 },
	{ name = "Princess No", field = 811000000, closed = true },
	{ name = "Root Abyss", field = 105200000, hub = "rootAbyss" },
	{ name = "Dorothy (Tower of Oz)", field = 992000000, hub = "seed" },
	{ name = "Gollux", field = 863000100, portal = 0 },
	{ name = "Hekaton", field = 241000200, closed = true },
	{ name = "Lotus", field = 350060000, closed = true },
	{ name = "Crimsonwood Keep Party Quest", field = 610030010, hub = "crimsonwood" },
	{ name = "Alien Visitor Party Quest", field = 861000000, hub = "alienVisitors" },
	{ name = "Balrog", field = 105100100, closed = true },
	{ name = "Pianus", field = 230040410, portal = "boss00" },
	{ name = "Papulatus", field = 220080000, closed = true },
	{ name = "Black Bean", field = 120040000 },
	{ name = "Krexel", field = 541020700, closed = true },
	{ name = "Captain Latanica", field = 541010060, closed = true },
}

local bosses: { BossRow } = {}
local bossChoices: { string } = {}
for _, row in compendiumBosses do
	if fieldLevelLimit(row.field) ~= nil then
		table.insert(bosses, row)
		table.insert(bossChoices, `#b{row.name}#k`)
	end
end

local function destinationName(destination: Destination): string
	if type(destination) == "string" then
		return destination
	end
	return (string.gsub(fieldName(destination), "\\r\\n$", ""))
end

local function choicesFor(destinations: { Destination }): { string }
	local choices = {}
	for _, destination in destinations do
		table.insert(choices, `#b{destinationName(destination)}#k`)
	end
	return choices
end

local function goToBoss(user: User, npc: Npc)
	local row = bosses[npc:askMenu("", bossChoices) + 1]
	if row == nil then
		return
	end
	if row.closed then
		npc:sayOk(`#b{row.name}#k is not open yet.`)
	elseif npc:askYesNo(`Travel to #b{row.name}#k?`) then
		if row.hub ~= nil then
			mirror.enter(user, row.hub, row.field)
		else
			user:warp(row.field, row.portal)
		end
	end
end

local routes: { Route } = {
	{ name = "Town maps", destinations = towns, choices = choicesFor(towns) },
	{ name = "Monster maps", destinations = monsterMaps, choices = choicesFor(monsterMaps) },
	{ name = "Mystic Fields", destinations = mysticFields, choices = choicesFor(mysticFields) },
	{ name = "Bosses", destinations = {}, choices = bossChoices, pick = goToBoss },
	{ name = "Internet Cafe", destinations = { 193000000 }, choices = {} },
}
local categories = {}
for _, route in routes do
	table.insert(categories, `#b{route.name}#k`)
end

local function go(user: User, npc: Npc, destination: Destination)
	if type(destination) == "string" then
		npc:sayOk("Travel to this destination is currently unavailable.")
		return
	end
	local name = destinationName(destination)
	if fieldLevelLimit(destination) == nil then
		npc:sayOk(`Travel to #b{name}#k is currently unavailable.`)
	elseif npc:askYesNo(`Travel to #b{name}#k?`) then
		local target = kritias.travelField(user, destination)
		if target == nil then
			npc:sayOk("Kritias cannot be reached that way yet. Follow the Kritias story from Neinheart in Ereve first.")
			return
		end
		user:warp(target)
	end
end

function eunice.travel(user: User, npc: Npc)
	local route = routes[npc:askMenu("", categories) + 1]
	if route == nil then
		return
	elseif route.pick ~= nil then
		route.pick(user, npc)
	elseif #route.destinations == 1 then
		go(user, npc, route.destinations[1])
	else
		local selection = npc:askMenu("", route.choices) + 1
		go(user, npc, route.destinations[selection])
	end
end

return eunice
