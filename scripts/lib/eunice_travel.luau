--!strict

local eunice = {}

type Destination = number | string
type Route = { name: string, destinations: { Destination }, choices: { string } }

local unknownWormholeEntrance = " "

local towns: { Destination } = {
	300000000, 680000000, 230000000, 910001000, 260000000, 541000000, 540000000,
	970020000, 211060010, 130000200, 863100000, 683010000, 310000000, 211000000,
	101072000, 101000000, 101050000, 130000000, 820000000, 223000000, 410000000,
	141000000, 120040000, 209000000, 101000200, 682000000, 401000000, 100000000,
	251000000, 744000000, 551000000, 103000000, 103040000, 222000000, 101000101,
	240000000, 104000000, 220000000, 150000000, 261000000, 910028000, 910027000,
	807000000, 250000000, 106020000, 800000000, 600000000, 120000000, 221000000,
	200000000, 800040000, 400000000, 102000000, 744000020, 140000000, 910022000,
	200100000, 865000000, 801000000, 105000000, 950000200, 240070000, 103050100,
	270000000, 550000000, 273000000, 230050000, 320000000,
}

local monsterMaps: { Destination } = {
	unknownWormholeEntrance, 240070300, 800020110, 610040000, 270030000, 211060000, 240040500,
	551030100, 211061000, 211041100, 240010501, 270020000, 910170100, 910160100,
	610030010, 863000100, 910180100, 682010200, 541000300, 241000200, 220050300,
	102040200, 240010700, 241000210, 241000220, 272010000, 910028600, 706041000,
	706041005, 273050000, 231040400, 401050000, 541020000, 502010010,
}

local mysticFields: { Destination } = { 931050800, 931050810, 931050820 }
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

local routes: { Route } = {
	{ name = "Town maps", destinations = towns, choices = choicesFor(towns) },
	{ name = "Monster maps", destinations = monsterMaps, choices = choicesFor(monsterMaps) },
	{ name = "Mystic Fields", destinations = mysticFields, choices = choicesFor(mysticFields) },
	{ name = "Bosses", destinations = {}, choices = {} },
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
	local level = fieldLevelLimit(destination)
	if level == nil then
		npc:sayOk(`Travel to #b{name}#k is currently unavailable.`)
	elseif user.level < level then
		npc:sayOk(`You must be level #r{level}#k to travel to #b{name}#k.`)
	elseif npc:askYesNo(`Travel to #b{name}#k?`) then
		user:warp(destination)
	end
end

function eunice.travel(user: User, npc: Npc)
	local route = routes[npc:askMenu("", categories) + 1]
	if #route.destinations == 0 then
		npc:sayOk("Boss travel is currently unavailable.")
	elseif #route.destinations == 1 then
		go(user, npc, route.destinations[1])
	else
		local selection = npc:askMenu("", route.choices) + 1
		go(user, npc, route.destinations[selection])
	end
end

return eunice
