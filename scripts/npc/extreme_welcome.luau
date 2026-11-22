--!strict
-- Spiegelette (9071006) in the Monster Park lobby: what Extreme is and the daily Extreme ticket exchange
local monsterPark = require("lib/monster_park")

local exchangeLines: { [string]: string } = {
	limit = "You've already made your exchange today. Come back tomorrow!",
	full = monsterPark.text.full,
}

local tier = user:monsterParkTier(monsterPark.extremeTier)
if tier == nil then
	npc:sayOk(monsterPark.text.unavailable)
	return
end
local pieces = monsterPark.extremeExchangePieces

local function explain()
	npc:sayNext(
		`My brother's park is child's play. In #bMonster Park Extreme#k my monsters grow as strong as your party! Adventurers of #bLv. {tier.levelMin}-{tier.levelMax}#k may enter through the gate on the far right, each with one #b#t{tier.ticket}##k.`
	)
	npc:sayOk(
		"Clear out enough of my monsters within 10 minutes and come talk to me inside. Then I'll show you a boss worth your time!"
	)
end

local function exchange()
	if not npc:askYesNo(
		`Once a day I'll trade you a #b#t{tier.ticket}##k for #b{pieces} #t{tier.piece}#s#k. You have #b{user:itemCount(tier.piece)}#k. Do you want to trade?`
	) then
		return
	end
	local result = user:monsterParkExchangeExtreme()
	if result == "ok" then
		npc:sayOk(`Here is your #b#t{tier.ticket}##k. Try not to cry in there!`)
	elseif result == "pieces" then
		npc:sayOk(`Come back when you have #b{pieces} #t{tier.piece}#s#k.`)
	else
		npc:sayOk(exchangeLines[result] or monsterPark.text.unavailable)
	end
end

local choice = npc:askMenu(monsterPark.text.spiegeletteGreeting .. "#b", {
	"What is Monster Park Extreme?",
	`Exchange {pieces} #t{tier.piece}#s for a #t{tier.ticket}#`,
})
if choice == 0 then
	explain()
elseif choice == 1 then
	exchange()
end
