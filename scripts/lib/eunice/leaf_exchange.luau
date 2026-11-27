--!strict

local leafExchange = {}

local kGmlId = 4033247
local kMlgId = 4430000
local kMesoCap = 9999999999
local kCashCap = 2147483647
local kGmlRedeemMesos = 1000000000
local kGmlMintMesos = 1100000000
local kMlgRedeemPoints = 1000000
local kMlgMintPoints = 1200000

local function formatNumber(value: number): string
	local text = string.format("%.0f", value)
	local out = ""
	local len = #text
	for i = 1, len do
		if i > 1 and (len - i + 1) % 3 == 0 then
			out ..= ","
		end
		out ..= string.sub(text, i, i)
	end
	return out
end

local function maxHoldable(user: User, itemId: number, upper: number): number
	if upper < 1 or not user:canHold(itemId, 1) then
		return 0
	end
	if user:canHold(itemId, upper) then
		return upper
	end
	local low = 1
	local high = upper - 1
	while low < high do
		local mid = math.floor((low + high + 1) / 2)
		if user:canHold(itemId, mid) then
			low = mid
		else
			high = mid - 1
		end
	end
	return low
end

local function redeemGml(speaker: Npc, user: User)
	local have = user:itemCount(kGmlId)
	if have < 1 then
		speaker:sayOk("You don't have enough leaves.")
		return
	end
	local room = math.floor((kMesoCap - user.money) / kGmlRedeemMesos)
	if room < 1 then
		speaker:sayOk("That would take you over the meso limit.")
		return
	end
	local limit = math.min(have, room)
	local count = speaker:askNumber(
		`How many #i{kGmlId}##t{kGmlId}# would you like to trade for #r{formatNumber(kGmlRedeemMesos)} mesos#k each?`,
		1,
		1,
		limit
	)
	if count < 1 or count > limit then
		speaker:sayOk("Please check your leaves and meso limit.")
		return
	end
	local payout = count * kGmlRedeemMesos
	if not user:exchange({ [kGmlId] = -count }, payout) then
		if user:itemCount(kGmlId) < count then
			speaker:sayOk("You don't have enough leaves.")
		elseif user.money > kMesoCap - payout then
			speaker:sayOk("That would take you over the meso limit.")
		else
			speaker:sayOk("The trade could not be completed.")
		end
		return
	end
	speaker:sayOk(`You traded #b#t{kGmlId}##k x{count} for #r{formatNumber(payout)} mesos#k.`)
end

local function mintGml(speaker: Npc, user: User)
	local affordable = math.floor(user.money / kGmlMintMesos)
	if affordable < 1 then
		speaker:sayOk("You don't have enough mesos.")
		return
	end
	local limit = maxHoldable(user, kGmlId, affordable)
	if limit < 1 then
		speaker:sayOk("Please make room in your ETC inventory.")
		return
	end
	local count = speaker:askNumber(
		`How many #i{kGmlId}##t{kGmlId}# would you like? (#r{formatNumber(kGmlMintMesos)} mesos#k each)`,
		1,
		1,
		limit
	)
	if count < 1 or count > limit then
		speaker:sayOk("Please check your mesos and ETC inventory.")
		return
	end
	local cost = count * kGmlMintMesos
	if not user:exchange({ [kGmlId] = count }, -cost) then
		if user.money < cost then
			speaker:sayOk("You don't have enough mesos.")
		elseif not user:canHold(kGmlId, count) then
			speaker:sayOk("Please make room in your ETC inventory.")
		else
			speaker:sayOk("The trade could not be completed.")
		end
		return
	end
	speaker:sayOk(`You have gained #b#t{kGmlId}##k x{count} for #r{formatNumber(cost)} mesos#k.`)
end

local function redeemMlg(speaker: Npc, user: User)
	local have = user:itemCount(kMlgId)
	if have < 1 then
		speaker:sayOk("You don't have enough leaves.")
		return
	end
	local room = math.floor((kCashCap - user.maplePoint) / kMlgRedeemPoints)
	if room < 1 then
		speaker:sayOk("That would take you over the Cash limit.")
		return
	end
	local limit = math.min(have, room)
	local count = speaker:askNumber(
		`How many #i{kMlgId}##t{kMlgId}# would you like to trade for #r{formatNumber(kMlgRedeemPoints)} Cash#k each?`,
		1,
		1,
		limit
	)
	if count < 1 or count > limit then
		speaker:sayOk("Please check your leaves and Cash limit.")
		return
	end
	local payout = count * kMlgRedeemPoints
	if not user:exchange({ [kMlgId] = -count }, 0, nil, { maplePoint = payout }) then
		if user:itemCount(kMlgId) < count then
			speaker:sayOk("You don't have enough leaves.")
		elseif user.maplePoint > kCashCap - payout then
			speaker:sayOk("That would take you over the Cash limit.")
		else
			speaker:sayOk("The trade could not be completed.")
		end
		return
	end
	speaker:sayOk(`You traded #b#t{kMlgId}##k x{count} for #r{formatNumber(payout)} Cash#k.`)
end

local function mintMlg(speaker: Npc, user: User)
	local affordable = math.floor(user.maplePoint / kMlgMintPoints)
	if affordable < 1 then
		speaker:sayOk("You don't have enough Cash.")
		return
	end
	local limit = maxHoldable(user, kMlgId, affordable)
	if limit < 1 then
		speaker:sayOk("Please make room in your ETC inventory.")
		return
	end
	local count = speaker:askNumber(
		`How many #i{kMlgId}##t{kMlgId}# would you like? (#r{formatNumber(kMlgMintPoints)} Cash#k each)`,
		1,
		1,
		limit
	)
	if count < 1 or count > limit then
		speaker:sayOk("Please check your Cash and ETC inventory.")
		return
	end
	local cost = count * kMlgMintPoints
	if not user:exchange({ [kMlgId] = count }, 0, nil, { maplePoint = -cost }) then
		if user.maplePoint < cost then
			speaker:sayOk("You don't have enough Cash.")
		elseif not user:canHold(kMlgId, count) then
			speaker:sayOk("Please make room in your ETC inventory.")
		else
			speaker:sayOk("The trade could not be completed.")
		end
		return
	end
	speaker:sayOk(`You have gained #b#t{kMlgId}##k x{count} for #r{formatNumber(cost)} Cash#k.`)
end

function leafExchange.open(speaker: Npc, user: User)
	local choice = speaker:askMenu("#b", {
		"Trade a Golden Maple Leaf for mesos",
		"Trade mesos for a Golden Maple Leaf",
		"Trade Maple Leaf Gold for Cash",
		"Trade Cash for a Maple Leaf Gold",
	})
	if choice == 0 then
		redeemGml(speaker, user)
	elseif choice == 1 then
		mintGml(speaker, user)
	elseif choice == 2 then
		redeemMlg(speaker, user)
	elseif choice == 3 then
		mintMlg(speaker, user)
	end
end

return leafExchange
