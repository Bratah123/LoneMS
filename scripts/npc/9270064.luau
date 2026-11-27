--!strict
-- Theme Park Owner (9270064), Free Market Entrance 910000000: cubing
local cubePrices = require("lib/cube_prices")

type Equip = { position: number, itemId: number, sn: string, bonus: boolean }
type Cube = { id: number, price: number?, carried: number, fee: number }
type Line = { text: string, stat: string, value: number, grade: number }
type Target = { stat: string, amount: number }

local bonusPotentialCube = 5062500
local cubeIds = { 2710000, 2710002, 2710003, 5062001, 5062009, 5062005, 5062006, bonusPotentialCube }
local ranks: { [number]: string } = {
	[0] = "#b(Rare)",
	[1] = "#b(Rare)",
	[2] = "#d(Epic)",
	[3] = "#r(Unique)",
	[4] = "#g(Legendary)",
}
local alertSurchargePercent = 20
local maxTargets = 3
local maxTargetAmount = 999
local pageSize = 15

local refusals: { [string]: string } = {
	["not enough Maple Points"] = "You don't have enough Cash for that roll.",
	["not enough meso for the reveal fee"] = "You don't have enough mesos for the reveal fee.",
	["cube or fragment does not fit"] = "Please make room in your inventory for the cube fragment.",
	["no item serial free"] = "Please make room in your inventory for the cube fragment.",
	["cube supply changed"] = "Your cubes changed. Please talk to me again.",
}

local function pick(prompt: string, labels: { string }, extra: string?): number?
	local first = 1
	while true do
		local last = math.min(first + pageSize - 1, #labels)
		local choices = {}
		for i = first, last do
			table.insert(choices, labels[i])
		end
		local nextRow = if last < #labels then #choices + 1 else nil
		if nextRow then table.insert(choices, "Next page") end
		local previousRow = if first > 1 then #choices + 1 else nil
		if previousRow then table.insert(choices, "Previous page") end
		local extraRow = if extra then #choices + 1 else nil
		if extra then table.insert(choices, extra) end
		local row = npc:askMenu(prompt .. "\r\n#b", choices) + 1
		if row == nextRow then
			first += pageSize
		elseif row == previousRow then
			first -= pageSize
		elseif row == extraRow then
			return nil
		else
			return first + row - 1
		end
	end
end

local function lineLabel(line: Line): string
	return `{ranks[line.grade] or ""}#k {line.text}`
end

local function lineRows(lines: { Line }): { string }
	local rows = {}
	for _, line in lines do
		table.insert(rows, lineLabel(line))
	end
	return rows
end

local function targetText(targets: { Target }): string
	local rows = {}
	for _, target in targets do
		table.insert(rows, `{target.stat} (at least {target.amount})`)
	end
	return table.concat(rows, "\r\n")
end

local function pickEquip(): Equip?
	local equips = user:themeParkEquips()
	if #equips == 0 then
		npc:sayOk("You need equipment with revealed potential. Come back once you have some!")
		return nil
	end
	local labels = {}
	for _, equip in equips do
		local worn = if equip.position < 0 then " (worn)" else ""
		table.insert(labels, `#i{equip.itemId}##t{equip.itemId}#{worn}`)
	end
	local index = pick("Welcome to the Theme Park! Which equipment shall I cube for you?", labels)
	return if index then equips[index] else nil
end

local function cubeCost(cube: Cube): string
	if cube.carried > 0 then
		return `1 of your {cube.carried} carried`
	end
	return `{cube.price} Cash`
end

local function pickCube(equip: Equip): Cube?
	local cubes: { Cube } = {}
	local labels = {}
	for _, id in cubeIds do
		local fee = user:themeParkCubeFee(equip.position, equip.sn, id)
		local carried = user:themeParkCarried(id)
		local price = cubePrices.of(id)
		if fee and (carried > 0 or price) then
			local cube: Cube = { id = id, price = price, carried = carried, fee = fee }
			table.insert(cubes, cube)
			table.insert(labels, `#i{id}##t{id}# ({cubeCost(cube)})`)
		end
	end
	if #cubes == 0 then
		npc:sayOk("None of my cubes can work on that item right now.")
		return nil
	end
	local index = pick(`Which cube would you like to use on #t{equip.itemId}#?`, labels)
	return if index then cubes[index] else nil
end

local function pickTargets(equip: Equip, cube: Cube): { Target }?
	local stats = user:themeParkStats(equip.position, equip.sn, cube.id)
	if #stats == 0 then
		npc:sayOk("I can't find any stats that cube could give.")
		return nil
	end
	local targets: { Target } = {}
	while #targets < maxTargets do
		local prompt = "Pick a stat to aim for. N stands for its value."
		if #targets > 0 then
			prompt ..= `\r\n\r\nAiming for, all together:\r\n#k{targetText(targets)}`
		end
		local index = pick(prompt, stats, if #targets > 0 then "Start cubing" else nil)
		if not index then break end
		local stat = stats[index]
		local amount = npc:askNumber(`How much #b{stat}#k do you want in total, over every line?`, 1, 1, maxTargetAmount)
		table.insert(targets, { stat = stat, amount = amount })
	end
	return targets
end

local function reached(lines: { Line }, targets: { Target }): boolean
	for _, target in targets do
		local total = 0
		for _, line in lines do
			if line.stat == target.stat then
				total += line.value
			end
		end
		if total < target.amount then return false end
	end
	return true
end

local function rollCost(cube: Cube, surcharge: number): (boolean, number?)
	local carried = user:themeParkCarried(cube.id) > 0
	if carried then return true, surcharge end
	if cube.price then return false, cube.price + surcharge end
	return false, nil
end

local function costText(cube: Cube, carried: boolean, cost: number): string
	local parts = {}
	if carried then table.insert(parts, `1 #t{cube.id}# (#c{cube.id}# left)`) end
	if cost > 0 then table.insert(parts, `{cost} Cash`) end
	return table.concat(parts, " and ")
end

local equip = pickEquip()
if not equip then return end
local cube = pickCube(equip)
if not cube then return end

local bonus = cube.id == bonusPotentialCube
local surcharge = 0
local targets: { Target }? = nil
if cube.price then
	local alert = math.floor(cube.price * alertSurchargePercent / 100)
	local mode = npc:askMenu("How would you like to cube?\r\n#b", {
		"Cube normally.",
		`Stop me when I get the stats I want. (+{alert} Cash per cube)`,
	})
	if mode == 1 then
		targets = pickTargets(equip, cube)
		if not targets or #targets == 0 then return end
		surcharge = alert
	end
end

local feeText = if cube.fee > 0 then ` + {cube.fee} mesos` else ""
local lines: { Line } = user:themeParkLines(equip.position, equip.sn, bonus)
local header = if targets then "Press Next to cube." else "Pick any line to cube it."
while true do
	local carried, cost = rollCost(cube, surcharge)
	if not cost then
		npc:sayOk(`You have no #t{cube.id}# left.`)
		return
	end
	local rows = lineRows(lines)
	local prompt = `{header}\r\n#t{equip.itemId}#, next roll: {costText(cube, carried, cost)}{feeText}`
	if targets then
		prompt ..= `\r\nStopping at:\r\n{targetText(targets)}`
		npc:sayNext(prompt .. "\r\n\r\n" .. table.concat(rows, "\r\n"))
	else
		if #rows == 0 then table.insert(rows, "#bCube") end
		table.insert(rows, "#kStop cubing")
		if npc:askMenu(prompt .. "\r\n", rows) + 1 == #rows then return end
	end
	local result, reason = user:themeParkCube(equip.position, equip.sn, cube.id, carried, cost)
	if not result then
		npc:sayOk(refusals[reason] or "That item can't be cubed right now. Please check it and talk to me again.")
		return
	end
	if cost > 0 then
		user:progressMessage(`You have lost {cost} Maple Points.`)
	end
	lines = result.lines
	header = if targets then "Press Next to cube again." else "Pick any line to cube again."
	if targets and reached(lines, targets) then
		local shown = table.concat(lineRows(lines), "\r\n")
		local prompt = `#rThe stats you wanted have appeared!#k\r\n\r\n{shown}`
		if npc:askYesNo(`{prompt}\r\n\r\nKeep these lines and stop cubing?`, { noEnter = true, noEsc = true }) then
			npc:sayOk(`Enjoy your #t{equip.itemId}#!`)
			return
		end
	end
end
