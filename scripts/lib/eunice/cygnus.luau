--!strict

local catalog = require("lib/eunice/catalog")
local cygnus = {}

type Offer = { id: number, price: number, minutes: number?, label: string? }
local cardsAndItems: { Offer } = {
	{ id = 5211121, price = 2, minutes = 120, label = "2x EXP Card (2 hours)" },
	{ id = 5360056, price = 2, minutes = 120, label = "2x Drop/Meso Card (2 hours)" },
	{ id = 5211048, price = 4, minutes = 240, label = "2x EXP Card (4 hours)" },
	{ id = 5360042, price = 4, minutes = 240, label = "2x Drop/Meso Card (4 hours)" },
	{ id = 2450042, price = 2, label = "2x EXP buff (1 hour after use)" },
	{ id = 2023145, price = 2, label = "2x item drop buff (1 hour after use)" },
	{ id = 2430692, price = 2 },
	{ id = 5750000, price = 4 },
}

local caseId = 3090005
local bitPieces = { 1680083, 1680084, 1680085, 1680086, 1680087, 1680088 }
local serviceOffers = {
	{ key = "pendant_slot", label = "Additional Pendant Slot", price = 20, days = 7 },
	{ key = "clone", label = "#i2022035#Clone (Maple Cola)", price = 20, days = 7 },
}

local function bits(speaker: Npc, player: User)
	local casePrice = 4
	local bitPrice = 2
	local choices = { `#i{caseId}##t{caseId}# #r({casePrice} Vote Points)#b` }
	for _, id in bitPieces do
		table.insert(choices, `#i{id}##t{id}# #r({bitPrice} Vote Points)#b`)
	end
	local choice = speaker:askMenu("Choose a Bit or a case for your Bits.\r\n#b", choices)
	if choice == 0 then
		catalog.buy(speaker, player, caseId, casePrice, "votePoint", nil, function()
			if player:quest(7022):getEx("e") ~= "1" then
				player:setBitsCase(caseId)
			end
		end)
	else
		catalog.buy(speaker, player, bitPieces[choice], bitPrice, "votePoint")
	end
end

function cygnus.open(speaker: Npc, player: User)
	local choices = {}
	for _, item in cardsAndItems do
		local label = item.label or `#t{item.id}#`
		table.insert(choices, `#i{item.id}#{label} #r({item.price} Vote Points)#b`)
	end
	table.insert(choices, "Bits")
	for _, service in serviceOffers do
		table.insert(choices, `{service.label} ({service.days} days) #r({service.price} Vote Points)#b`)
	end
	local choice = speaker:askMenu(`You have #r{player.votePoint}#k vote points. What would you like?\r\n#b`, choices) + 1
	if choice <= #cardsAndItems then
		local item = cardsAndItems[choice]
		catalog.buy(speaker, player, item.id, item.price, "votePoint", item.minutes)
	elseif choice == #cardsAndItems + 1 then
		bits(speaker, player)
	else
		local service = serviceOffers[choice - #cardsAndItems - 1]
		local description = if service.key == "clone" then "\r\nDouble-click your rental can in the Use tab to summon or dismiss your clone." else ""
		if speaker:askYesNo(`Spend #r{service.price} Vote Points#k on {service.label} for {service.days} days?{description}`) then
			if player:buyDonorService(service.key, "character", service.price, service.days * 1440, "votePoint") then
				if service.key == "clone" then
					player:refreshDonorBenefits()
					speaker:sayOk("Your Maple Cola is ready. Double-click the can marked Clone Soda in your Use inventory to summon or dismiss your clone.")
				else
					speaker:sayOk("Your second pendant slot is unlocked. Change channels or log in again to refresh the slot.")
				end
			else
				speaker:sayOk(if service.key == "clone" then "Please check your Vote Points and leave a free Use slot for a new rental can." else `Check your Vote Points and your current {service.label} before trying again.`)
			end
		end
	end
end

return cygnus
