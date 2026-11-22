--!strict
-- Mary (9071002) in the Monster Park lobby: ticket pieces for a ticket, or a ticket for mesos
local monsterPark = require("lib/monster_park")

type Tier = monsterPark.Tier

local exchangeLines: { [string]: string } = {
	full = monsterPark.text.full,
	unknown = "I don't have that kind of ticket.",
}

local buyLines: { [string]: string } = {
	meso = "You don't have enough mesos for that ticket.",
	limit = "I've sold you all the tickets I can for today. Come back tomorrow!",
	full = monsterPark.text.full,
	unknown = "I don't have that kind of ticket.",
}

local function tiers(): { Tier }
	local list: { Tier } = {}
	for _, name in monsterPark.tierNames do
		local tier = user:monsterParkTier(name)
		if tier ~= nil then
			table.insert(list, tier)
		end
	end
	return list
end

local function chooseTier(text: string, label: (Tier) -> string): Tier?
	local list = tiers()
	local choices: { string } = {}
	for _, tier in list do
		table.insert(choices, label(tier))
	end
	if #choices == 0 then
		npc:sayOk(monsterPark.text.unavailable)
		return nil
	end
	return list[npc:askMenu(text .. "#b", choices) + 1]
end

local function exchange()
	local pieces = monsterPark.piecesPerTicket
	local tier = chooseTier(`Bring me #b{pieces} ticket pieces#k and I'll make you a ticket. Which one do you want?`, function(tier: Tier): string
		return `#t{tier.ticket}# ({user:itemCount(tier.piece)} / {pieces} #t{tier.piece}#)`
	end)
	if tier == nil then
		return
	end
	local result = user:monsterParkExchangeTicket(tier.name)
	if result == "ok" then
		npc:sayOk(`Here is your #b#t{tier.ticket}##k. Have fun in the park!`)
	elseif result == "pieces" then
		npc:sayOk(`You need #b{pieces} #t{tier.piece}#s#k for a #t{tier.ticket}#.`)
	else
		npc:sayOk(exchangeLines[result] or monsterPark.text.unavailable)
	end
end

local function buy()
	local left = user:monsterParkTicketBuysLeft()
	if left <= 0 then
		npc:sayOk(buyLines.limit)
		return
	end
	local tier = chooseTier(`I can sell you #b{left}#k more ticket(s) today. Which one do you want?`, function(tier: Tier): string
		return `#t{tier.ticket}#: {monsterPark.withCommas(tier.price)} mesos`
	end)
	if tier == nil then
		return
	end
	if not npc:askYesNo(`One #b#t{tier.ticket}##k costs #b{monsterPark.withCommas(tier.price)} mesos#k. Do you want to buy it?`) then
		return
	end
	local result = user:monsterParkBuyTicket(tier.name)
	if result == "ok" then
		npc:sayOk(`Here is your #b#t{tier.ticket}##k. Have fun in the park!`)
	else
		npc:sayOk(buyLines[result] or monsterPark.text.unavailable)
	end
end

local choice = npc:askMenu(monsterPark.text.maryGreeting .. "#b", {
	"Exchange ticket pieces for a ticket",
	"Buy a ticket with mesos",
})
if choice == 0 then
	exchange()
elseif choice == 1 then
	buy()
end
