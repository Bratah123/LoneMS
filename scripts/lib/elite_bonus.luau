--!strict
-- The elite bonus stage items (Consume 2432391-2432398, 2432408, spec runOnPickup): each touch runs one reward

local eliteBonus = {}

eliteBonus.kExpPermilleLittle = 5
eliteBonus.kExpPermilleLotta = 20
eliteBonus.kMesoPerLevelLittle = 50
eliteBonus.kMesoPerLevelLotta = 300
eliteBonus.kFallbackMesoPerLevel = 100
eliteBonus.kPotionCount = 2
eliteBonus.kPowerElixirLevel = 70
eliteBonus.kPowerElixir = 2000005
eliteBonus.kElixir = 2000004
eliteBonus.rareItems = { 2340000, 2049100, 2049300, 2049400 }

-- A full bag still pays, so a touch is never lost
local function fallback(user: User)
	user:gainMoney(user.level * eliteBonus.kFallbackMesoPerLevel, true)
end

local function levelExp(user: User): number
	return user:expToLevel(user.level + 1) + user.exp
end

function eliteBonus.exp(user: User, permille: number)
	user:gainExp(math.max(1, math.floor(levelExp(user) * permille / 1000)), true)
end

function eliteBonus.meso(user: User, perLevel: number)
	user:gainMoney(user.level * perLevel, true)
end

function eliteBonus.potion(user: User)
	local potion = if user.level >= eliteBonus.kPowerElixirLevel then eliteBonus.kPowerElixir else eliteBonus.kElixir
	if not user:gainItem(potion, eliteBonus.kPotionCount) then
		fallback(user)
	end
end

function eliteBonus.equip(user: User, kind: string)
	if not user:gainRandomEquip(kind) then
		fallback(user)
	end
end

function eliteBonus.rare(user: User)
	if not user:gainItem(eliteBonus.rareItems[math.random(#eliteBonus.rareItems)], 1) then
		fallback(user)
	end
end

return eliteBonus
