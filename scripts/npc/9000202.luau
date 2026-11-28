--!strict
-- Spark (9000202), Free Market Entrance 910000000: Stone Shield potential transfer and Neville's secondary shop

type Line = { text: string, grade: number }
type TransferEquip = {
	position: number,
	itemId: number,
	sn: string,
	mainGrade: number,
	bonusGrade: number,
	summary: string,
}

local kStoneShield = 1092068
local kStoneShieldPrice = 25000
local kTransferPrice = 100000
local kExistingShieldTransferPrice = kTransferPrice - kStoneShieldPrice
local kNevilleNpc = 9072100
local kPageSize = 15

local ranks: { [number]: string } = {
	[1] = "#b(Rare)#k",
	[2] = "#d(Epic)#k",
	[3] = "#r(Unique)#k",
	[4] = "#g(Legendary)#k",
}

local menuRanks: { [number]: string } = {
	[1] = "(Rare)",
	[2] = "(Epic)",
	[3] = "(Unique)",
	[4] = "(Legendary)",
}

local function pick(prompt: string, labels: { string }): number?
	local first = 1
	while true do
		local last = math.min(first + kPageSize - 1, #labels)
		local choices = {}
		for i = first, last do
			table.insert(choices, labels[i])
		end
		local nextRow = if last < #labels then #choices + 1 else nil
		if nextRow then
			table.insert(choices, "Next page")
		end
		local previousRow = if first > 1 then #choices + 1 else nil
		if previousRow then
			table.insert(choices, "Previous page")
		end
		local row = npc:askMenu(prompt .. "\r\n#b", choices) + 1
		if row == nextRow then
			first += kPageSize
		elseif row == previousRow then
			first -= kPageSize
		else
			return first + row - 1
		end
	end
end

local function equipLabel(equip: TransferEquip): string
	local rank = menuRanks[equip.mainGrade]
	local detail = if rank and equip.summary ~= ""
		then ` {rank} - {equip.summary}`
		elseif rank then ` {rank}`
		else ""
	local bonus = if equip.bonusGrade > 0 then " + Bonus" else ""
	return `#i{equip.itemId}##t{equip.itemId}#{detail}{bonus}`
end

local function pickEquip(prompt: string, equips: { TransferEquip }): TransferEquip?
	local labels = {}
	for _, equip in equips do
		table.insert(labels, equipLabel(equip))
	end
	local index = pick(prompt, labels)
	return if index then equips[index] else nil
end

local function formatLines(heading: string, grade: number, lines: { Line }): string?
	if #lines == 0 then
		return nil
	end
	local rows = { `{heading} {ranks[grade] or ""}` }
	for _, line in lines do
		table.insert(rows, `  {ranks[line.grade] or ""} {line.text}`)
	end
	return table.concat(rows, "\r\n")
end

local function buyRefusal(reason: string): string
	local messages: { [string]: string } = {
		["not enough Maple Points"] = `You need #r{kStoneShieldPrice} Cash#k to buy a #t{kStoneShield}#.`,
		["equip inventory full"] = "Please make room in your Equip inventory first.",
		["no item serial free"] = "Unable to complete the purchase right now. Please try again shortly.",
		["busy"] = "Finish your current trade, shop, or storage action first.",
		["finish the Return Scroll choice first"] = "Finish your Return Scroll choice first.",
	}
	return messages[reason] or "I cannot sell a Stone Shield right now."
end

local function transferRefusal(reason: string, price: number): string
	local messages: { [string]: string } = {
		["cannot use a Stone Shield as the secondary"] = "You cannot transfer potential between two Stone Shields.",
		["not an eligible secondary weapon"] = "That equipment is not an eligible secondary weapon.",
		["equip cannot hold potential"] = "That secondary weapon cannot hold potential.",
		["fixed or blocked potential"] = "That secondary weapon has fixed or blocked potential.",
		["equipment trace"] = "Restore your equipment trace before transferring potential.",
		["equip sealed"] = "Unlock your sealed secondary weapon before transferring potential.",
		["secondary held"] = "That secondary weapon is currently locked in another action.",
		["secondary expired"] = "That secondary weapon has expired.",
		["secondary changed"] = "That secondary weapon changed or moved. Please try again.",
		["Stone Shield held"] = "That Stone Shield is currently locked in another action.",
		["Stone Shield expired"] = "That Stone Shield has expired.",
		["Stone Shield sealed"] = "Unlock that Stone Shield before transferring.",
		["Stone Shield trace"] = "That Stone Shield is an equipment trace.",
		["Stone Shield not empty"] = "That Stone Shield already has potential. Please choose an empty Stone Shield.",
		["Stone Shield changed"] = "That Stone Shield changed or moved. Please try again.",
		["no potential"] = "That item has no revealed potential to transfer.",
		["potential not revealed"] = "Reveal the potential on that item first.",
		["bonus potential not revealed"] = "Reveal the bonus potential on that item first.",
		["equip inventory full"] = "Please make room in your Equip inventory for the new Stone Shield.",
		["not enough Maple Points"] = `You need #r{price} Cash#k to transfer potential.`,
		["no item serial free"] = "Unable to complete the transfer right now. Please try again shortly.",
		["busy"] = "Finish your current trade, shop, or storage action first.",
		["finish the Return Scroll choice first"] = "Finish your Return Scroll choice first.",
	}
	return messages[reason] or "I cannot transfer that potential right now."
end

local function buyStoneShield()
	if user.maplePoint < kStoneShieldPrice then
		npc:sayOk(buyRefusal("not enough Maple Points"))
		return
	end
	if not npc:askYesNo(`Buy #i{kStoneShield}# #b#t{kStoneShield}##k for #r{kStoneShieldPrice} Cash#k?\r\nCurrent Cash: #r{user.maplePoint}#k`) then
		return
	end
	local slot, reason = user:buyStoneShield()
	if not slot then
		npc:sayOk(buyRefusal(reason))
		return
	end
	user:progressMessage(`You have lost {kStoneShieldPrice} Maple Points.`)
	npc:sayOk(`You received #i{kStoneShield}# #b#t{kStoneShield}##k.`)
end

local function transferToStoneShield()
	local secondaries = user:listTransferableSecondaries(true)
	if #secondaries == 0 then
		npc:sayOk("You have no eligible secondary weapons with revealed potential in your Equip inventory. Unequip your secondary weapon first.")
		return
	end
	local selected = pickEquip("Which secondary weapon's potential would you like to transfer onto a Stone Shield?", secondaries)
	if not selected then
		return
	end
	local emptyShields = user:listEmptyStoneShields()
	local targetShield: TransferEquip? = nil
	if #emptyShields > 0 then
		local labels = {}
		for _, shield in emptyShields do
			table.insert(labels, `#i{shield.itemId}##t{shield.itemId}# (Existing empty shield - {kExistingShieldTransferPrice} Cash)`)
		end
		table.insert(labels, `#i{kStoneShield}##t{kStoneShield}# (New Stone Shield - {kTransferPrice} Cash)`)
		local chosen = pick("Which Stone Shield would you like to transfer the potential onto?", labels)
		if not chosen then
			return
		end
		if chosen <= #emptyShields then
			targetShield = emptyShields[chosen]
		end
	end
	local expectedPrice = if targetShield then kExistingShieldTransferPrice else kTransferPrice
	local quote, reason = user:quoteSecondaryToStoneShield(
		selected.position,
		selected.sn,
		if targetShield then targetShield.position else nil,
		if targetShield then targetShield.sn else nil
	)
	if not quote then
		npc:sayOk(transferRefusal(reason, expectedPrice))
		return
	end
	local destination = if quote.usingExistingShield
		then `your existing #i{kStoneShield}# #b#t{kStoneShield}##k`
		else `a new #i{kStoneShield}# #b#t{kStoneShield}##k`
	local sections = {
		`Transfer potential from #i{quote.secondaryId}# #b#t{quote.secondaryId}##k onto {destination}?`,
		`Cost: #r{quote.price} Cash#k (Current Cash: #r{user.maplePoint}#k)`,
	}
	local mainText = formatLines("Main Potential:", quote.mainGrade, quote.mainLines)
	if mainText then
		table.insert(sections, mainText)
	end
	local bonusText = formatLines("Bonus Potential:", quote.bonusGrade, quote.bonusLines)
	if bonusText then
		table.insert(sections, bonusText)
	end
	table.insert(sections, "#rYour secondary weapon's main and bonus potential will be cleared.#k\r\nBase stats, scrolls, stars, flames, and nebulites stay on your secondary.")
	if not npc:askYesNo(table.concat(sections, "\r\n\r\n")) then
		return
	end
	local slot, err = user:transferSecondaryToStoneShield(
		selected.position,
		quote.secondarySn,
		if targetShield then targetShield.position else nil,
		if targetShield then targetShield.sn else nil
	)
	if not slot then
		npc:sayOk(transferRefusal(err, quote.price))
		return
	end
	user:progressMessage(`You have lost {quote.price} Maple Points.`)
	npc:sayOk(`Transferred your #b#t{quote.secondaryId}##k potential onto {destination}.`)
end

local function transferToSecondary()
	local shields = user:listTransferableStoneShields()
	if #shields == 0 then
		npc:sayOk(`You have no #t{kStoneShield}# with revealed potential in your Equip inventory.`)
		return
	end
	local secondaries = user:listTransferableSecondaries(false)
	if #secondaries == 0 then
		npc:sayOk("You have no eligible secondary weapons in your Equip inventory. Unequip your secondary weapon first.")
		return
	end
	local shield = pickEquip("Which Stone Shield would you like to transfer potential from?", shields)
	if not shield then
		return
	end
	local secondary = pickEquip("Which secondary weapon would you like to transfer potential onto?", secondaries)
	if not secondary then
		return
	end
	local quote, reason = user:quoteStoneShieldToSecondary(shield.position, shield.sn, secondary.position, secondary.sn)
	if not quote then
		npc:sayOk(transferRefusal(reason, kTransferPrice))
		return
	end
	local sections = {
		`Transfer potential from #i{kStoneShield}# #b#t{kStoneShield}##k onto #i{quote.secondaryId}# #b#t{quote.secondaryId}##k?`,
		`Cost: #r{quote.price} Cash#k (Current Cash: #r{user.maplePoint}#k)`,
	}
	local mainText = formatLines("Main Potential (on secondary):", quote.shieldMainGrade, quote.shieldMainLines)
	if mainText then
		table.insert(sections, mainText)
	end
	local bonusText = formatLines("Bonus Potential (on secondary):", quote.shieldBonusGrade, quote.shieldBonusLines)
	if bonusText then
		table.insert(sections, bonusText)
	end
	local warning = "#rThe selected Stone Shield will be consumed.#k"
	if quote.secondaryHasPotential then
		warning ..= "\r\n#rYour selected secondary weapon's existing potential will be overwritten.#k"
	end
	warning ..= "\r\nBase stats, scrolls, stars, flames, and nebulites on your secondary are preserved."
	table.insert(sections, warning)
	if not npc:askYesNo(table.concat(sections, "\r\n\r\n")) then
		return
	end
	local ok, err = user:transferStoneShieldToSecondary(quote.shieldPosition, quote.shieldSn, secondary.position, quote.secondarySn)
	if not ok then
		npc:sayOk(transferRefusal(err, quote.price))
		return
	end
	user:progressMessage(`You have lost {quote.price} Maple Points.`)
	npc:sayOk(`Transferred the potential onto #i{quote.secondaryId}# #b#t{quote.secondaryId}##k.`)
end

local choice = npc:askMenu(
	`The secondary weapon I have prepared for you is the #i{kStoneShield}# #b#t{kStoneShield}##k.\r\nCurrent Cash: #r{user.maplePoint}#k\r\nTo buy other secondary weapons, select #bBuy Secondary Equipment#k below.\r\n#b`,
	{
		`Buy a Stone Shield for {kStoneShieldPrice} Cash`,
		`Transfer a secondary weapon's potential onto a Stone Shield ({kExistingShieldTransferPrice} Cash existing / {kTransferPrice} Cash new)`,
		`Transfer a Stone Shield's potential onto a secondary weapon for {kTransferPrice} Cash`,
		"Buy Secondary Equipment",
	}
)

if choice == 0 then
	buyStoneShield()
elseif choice == 1 then
	transferToStoneShield()
elseif choice == 2 then
	transferToSecondary()
elseif choice == 3 then
	npc:speaker(kNevilleNpc):openShop(kNevilleNpc)
end
