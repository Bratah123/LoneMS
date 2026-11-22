--!strict
-- Box of Greed (2430675), Item.wz spec script consume_2430675: dropped by The Spiegular in the Hidden Treasure Vault
local monsterPark = require("lib/monster_park")

local kMesoMin = 5000
local kMesoMax = 50000
local kCoinMin = 1
local kCoinMax = 3
-- String.wz 2023125-2023128 Extreme Red, Green, Blue and Gold Potions
local kExtremePotions = { 2023125, 2023126, 2023127, 2023128 }
-- String.wz 2450056 Monster Park 1.3X EXP Coupon (30 minutes)
local kExpCoupon = 2450056

-- One pick by weight, a server choice
local kRewards = {
	{ kind = "meso", weight = 50 },
	{ kind = "coin", weight = 30 },
	{ kind = "potion", weight = 15 },
	{ kind = "coupon", weight = 5 },
}

local function pick(): string
	local total = 0
	for _, reward in kRewards do
		total += reward.weight
	end
	local roll = math.random(1, total)
	for _, reward in kRewards do
		roll -= reward.weight
		if roll <= 0 then
			return reward.kind
		end
	end
	return kRewards[1].kind
end

local kind = pick()
if kind == "meso" then
	local meso = math.random(kMesoMin, kMesoMax) * monsterPark.tierNumber(user)
	if not user:exchange({ [item.id] = -1 }, meso) then
		npc:sayOk("You cannot hold any more mesos. The box stays closed.")
		return
	end
	npc:sayOk(`You open the Box of Greed and find #b{monsterPark.withCommas(meso)} mesos#k!`)
	return
end

local reward = kExpCoupon
local count = 1
local tab = "Use"
if kind == "coin" then
	reward = monsterPark.coin
	count = math.random(kCoinMin, kCoinMax)
	tab = "Etc"
elseif kind == "potion" then
	reward = kExtremePotions[math.random(1, #kExtremePotions)]
end
if not user:exchange({ [item.id] = -1, [reward] = count }) then
	npc:sayOk(`Please make room in your {tab} inventory first. The box stays closed.`)
	return
end
npc:sayOk(`You open the Box of Greed and find #b{count} #t{reward}##k!`)
