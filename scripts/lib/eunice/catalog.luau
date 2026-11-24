--!strict

local catalog = {}
export type Currency = "maplePoint" | "votePoint" | "donationPoint"

function catalog.buy(speaker: Npc, user: User, itemId: number, price: number, currency: Currency, periodMinutes: number?, afterPurchase: ((number) -> ())?): boolean
	local balance = if currency == "maplePoint" then user.maplePoint elseif currency == "votePoint" then user.votePoint else user.donationPoint
	local label = if currency == "maplePoint" then "Cash" elseif currency == "votePoint" then "Vote Points" else "donation points"
	local limit = math.min(itemSlotMax(itemId), 100, math.floor(balance / price))
	if limit < 1 then
		speaker:sayOk(`You need {price} {label} to buy #t{itemId}#.`)
		return false
	end
	local count = speaker:askNumber(`How many would you like? (1 #i{itemId}##t{itemId}# for #r{price} {label}#k)`, 1, 1, limit)
	local charge = -price * count
	local points = if currency == "maplePoint" then { maplePoint = charge } elseif currency == "votePoint" then { votePoint = charge } else { donationPoint = charge }
	if count < 1 or count > limit or not user:exchange({ [itemId] = count }, 0, nil, points, periodMinutes) then
		speaker:sayOk(`Please check your {label} and make room in your inventory.`)
		return false
	end
	if afterPurchase then
		afterPurchase(-charge)
	end
	speaker:sayOk(`You have gained #b#t{itemId}##k x{count}.`)
	return true
end

return catalog
