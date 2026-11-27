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

local function withCommas(value: number): string
	local text = string.format("%.0f", value)
	local sign = ""
	if text:sub(1, 1) == "-" then
		sign = "-"
		text = text:sub(2)
	end
	local formatted = text:reverse():gsub("(%d%d%d)", "%1,"):reverse()
	if formatted:sub(1, 1) == "," then
		formatted = formatted:sub(2)
	end
	return sign .. formatted
end

local function formatChance(chance: number): string
	if chance >= 100 then
		return "100%"
	end
	if chance > 0 and chance < 0.01 then
		return "<0.01%"
	end
	local text = string.format("%.2f", chance):gsub("0+$", ""):gsub("%.$", "")
	return text .. "%"
end

local function formatQuantity(minCount: number, maxCount: number): string
	if maxCount <= 1 then
		return ""
	end
	if minCount == maxCount then
		return ` x{minCount}`
	end
	return ` x{minCount}-{maxCount}`
end

local function mobLabel(id: number, name: string): string
	return if name ~= "" then `#o{id}#` else `Monster {id}`
end

local ELEMENT_NAMES: { [string]: string } = {
	F = "Fire",
	I = "Ice",
	L = "Lightning",
	S = "Poison",
	H = "Holy",
	D = "Dark",
	P = "Physical",
	U = "Undead",
	G = "Gravity",
}

local ELEMENT_STATES: { [string]: string } = {
	["1"] = "Immune",
	["2"] = "Strong",
	["3"] = "Weak",
}

local function formatElemAttr(attr: string): string
	if attr == "" then
		return "None"
	end
	local parts = {}
	for letter, grade in attr:gmatch("(%a)(%d+)") do
		local elem = ELEMENT_NAMES[letter:upper()]
		local state = ELEMENT_STATES[grade]
		if elem and state then
			table.insert(parts, `{elem} ({state})`)
		end
	end
	return if #parts > 0 then table.concat(parts, ", ") else "None"
end

local function pickFieldMob(speaker: Npc, user: User, prompt: string)
	local mobs = user.field:mobs()
	if #mobs == 0 then
		speaker:sayOk("There are no monsters in this map.")
		return nil
	end
	local choices = {}
	for _, mob in mobs do
		local tag = if mob.boss then " #r[Boss]#b" else ""
		table.insert(choices, `{mobLabel(mob.id, mob.name)} (Lv. {mob.level}){tag}`)
	end
	return mobs[choose(speaker, prompt .. "\r\n", choices)]
end

local function checkMobDrops(speaker: Npc, user: User)
	local mob = pickFieldMob(speaker, user, "Select a monster to check its drops:")
	if mob == nil then
		return
	end
	local drops = user.field:mobDrops(mob.id)
	if drops == nil or (drops.meso == nil and #drops.items == 0) then
		speaker:sayOk(`#b{mobLabel(mob.id, mob.name)}#k has no drops.`)
		return
	end
	local lines = { `#e#b{mobLabel(mob.id, mob.name)}#k#n (Lv. {mob.level}) Drops:` }
	if drops.meso ~= nil then
		local meso = drops.meso
		local amount = if meso.min == meso.max
			then withCommas(meso.min)
			else `{withCommas(meso.min)} - {withCommas(meso.max)}`
		local piles = if meso.piles > 1 then ` x{meso.piles}` else ""
		table.insert(lines, `#bMesos#k: {amount}{piles} ({formatChance(meso.chance)})`)
	end
	for _, item in drops.items do
		local qty = formatQuantity(item.min, item.max)
		local tags = ""
		if item.questId > 0 then
			tags ..= " #r[Quest]#k"
		end
		if item.global then
			tags ..= " #g[Global]#k"
		end
		table.insert(lines, `#v{item.id}# #b#t{item.id}##k{qty} - {formatChance(item.chance)}{tags}`)
	end
	speaker:sayOk(table.concat(lines, "\r\n"))
end

local function checkMobStats(speaker: Npc, user: User)
	local picked = pickFieldMob(speaker, user, "Select a monster to check its stats:")
	if picked == nil then
		return
	end
	local stats = user.field:mobStats(picked.id)
	if stats == nil then
		speaker:sayOk("Could not load stats for that monster.")
		return
	end
	local headerTags = ""
	if stats.boss then
		headerTags ..= " #r[Boss]#k"
	end
	if stats.buffed then
		headerTags ..= " #d[Buffed Channel]#k"
	end
	local hpLine = `HP: #b{withCommas(stats.maxHp)}#k`
	if stats.fixedDamage > 0 then
		hpLine ..= ` (Fixed Damage: {withCommas(stats.fixedDamage)})`
	end
	local expLine = `EXP: #b{withCommas(stats.exp)}#k`
	if stats.expRate > 1 and stats.baseExp > 0 then
		expLine ..= ` (Base {withCommas(stats.baseExp)} x{stats.expRate})`
	end
	local lines = {
		`#e#b{mobLabel(stats.id, stats.name)}#k#n (ID: {stats.id}){headerTags}`,
		`Level: #b{stats.level}#k`,
		hpLine,
		`MP: #b{withCommas(stats.maxMp)}#k`,
		expLine,
	}
	if stats.maplePoints > 0 then
		table.insert(lines, `Maple Points: #b{withCommas(stats.maplePoints)}#k (avg)`)
	end
	table.insert(lines, `Weapon Attack: #b{withCommas(stats.pad)}#k`)
	table.insert(lines, `Magic Attack: #b{withCommas(stats.mad)}#k`)
	table.insert(lines, `Physical Defense: #b{withCommas(stats.pdd)}#k ({stats.pdr}% PDR)`)
	table.insert(lines, `Magic Defense: #b{withCommas(stats.mdd)}#k ({stats.mdr}% MDR)`)
	table.insert(lines, `Accuracy: #b{withCommas(stats.acc)}#k | Avoidability: #b{withCommas(stats.eva)}#k`)
	table.insert(lines, `Knockback: #b{withCommas(stats.pushed)}#k | Speed: #b{stats.speed}#k`)
	if stats.hpRecovery > 0 or stats.mpRecovery > 0 then
		table.insert(
			lines,
			`Recovery: HP #b{withCommas(stats.hpRecovery)}#k / MP #b{withCommas(stats.mpRecovery)}#k`
		)
	end
	table.insert(lines, `Elemental Attributes: #b{formatElemAttr(stats.elemAttr)}#k`)
	local traits =
		`Boss: {if stats.boss then "Yes" else "No"} | Undead: {if stats.undead then "Yes" else "No"} | Aggressive: {if stats.firstAttack then "Yes" else "No"} | Body Attack: {if stats.bodyAttack then "Yes" else "No"}`
	if stats.invincible then
		traits ..= " | Invincible: Yes"
	end
	table.insert(lines, traits)
	speaker:sayOk(table.concat(lines, "\r\n"))
end

local function checkItemDroppers(speaker: Npc, user: User)
	local raw = speaker:askText("Enter the name (or ID) of the item you want to search for:", "", 2, 64)
	local query = raw:match("^%s*(.-)%s*$") or ""
	if #query < 2 then
		speaker:sayOk("Please enter at least 2 characters to search.")
		return
	end
	local items, totalMatches = user.field:searchDropItems(query)
	if #items == 0 then
		local safeQuery = query:gsub("#", "")
		speaker:sayOk(`No monsters drop any item matching "#b{safeQuery}#k".`)
		return
	end
	local picked = items[1]
	if #items > 1 then
		local choices = {}
		for _, item in items do
			local label = if item.name ~= "" then `#t{item.id}#` else `Item {item.id}`
			table.insert(choices, `#v{item.id}# {label}`)
		end
		local prompt = if totalMatches > #items
			then `Showing the top {#items} of {totalMatches} matching items. Narrow your search for fewer results.\r\n`
			else `Found {#items} matching items. Select one:\r\n`
		picked = items[choose(speaker, prompt, choices)]
	end
	local result = user.field:itemDroppers(picked.id)
	local pickedLabel = if picked.name ~= "" then `#t{picked.id}#` else `Item {picked.id}`
	if #result.globals == 0 and #result.mobs == 0 then
		speaker:sayOk(`No monsters currently drop #v{picked.id}# #b{pickedLabel}#k.`)
		return
	end
	local lines = { `#v{picked.id}# #e#b{pickedLabel}#k#n (ID: {picked.id})` }
	for _, globalDrop in result.globals do
		local qty = formatQuantity(globalDrop.min, globalDrop.max)
		local questTag = if globalDrop.questId > 0 then " #r[Quest]#k" else ""
		table.insert(
			lines,
			`#g[Global]#k All monsters Lv. {globalDrop.minLevel}-{globalDrop.maxLevel}{qty} - {formatChance(globalDrop.chance)}{questTag}`
		)
	end
	for _, mob in result.mobs do
		local qty = formatQuantity(mob.min, mob.max)
		local questTag = if mob.questId > 0 then " #r[Quest]#k" else ""
		table.insert(
			lines,
			`#b{mobLabel(mob.id, mob.name)}#k (Lv. {mob.level}){qty} - {formatChance(mob.chance)}{questTag}`
		)
	end
	if result.totalMobs > #result.mobs then
		table.insert(lines, `...and {result.totalMobs - #result.mobs} more monsters.`)
	end
	speaker:sayOk(table.concat(lines, "\r\n"))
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
	if choice == 1 then
		checkMobDrops(speaker, user)
	elseif choice == 2 then
		checkMobStats(speaker, user)
	elseif choice == 3 then
		checkItemDroppers(speaker, user)
	elseif choice == 7 then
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
