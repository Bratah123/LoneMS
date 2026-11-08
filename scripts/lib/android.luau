--!strict
-- The android coupons and boxes (Consume 2430215 to 2433800, spec script consume_<id>)
-- Each row gives the android, or a male / female pair picked by the character's gender, and the heart its String.wz text names

local android = {}

type Coupon = { android: number | { number }, heart: number? }

local beadedHeart = 1672008
local lidiumHeart = 1672007
local joyfulHeart = 1672029

-- Maidroid (1662027) has String.wz text but no Character.wz file in v162.4
local unavailable: { [number]: boolean } = {
	[2432155] = true,
	[2432454] = true,
}

local coupons: { [number]: Coupon } = {
	[2430215] = { android = { 1662004, 1662005 }, heart = 1672006 },
	[2430466] = { android = 1662006, heart = beadedHeart },
	[2430467] = { android = 1662007, heart = beadedHeart },
	[2430468] = { android = 1662008, heart = beadedHeart },
	[2430674] = { android = { 1662009, 1662010 }, heart = 1672009 },
	[2430725] = { android = { 1662013, 1662014 }, heart = 1672010 },
	[2430743] = { android = 1662011, heart = beadedHeart },
	[2430744] = { android = 1662012, heart = beadedHeart },
	-- Its text names no heart
	[2430795] = { android = { 1662015, 1662016 } },
	[2430910] = { android = 1662017, heart = beadedHeart },
	[2430911] = { android = 1662018, heart = beadedHeart },
	[2430969] = { android = 1662019, heart = beadedHeart },
	[2430970] = { android = 1662020, heart = beadedHeart },
	-- "a Happy Android and a Happy Heart": the Jovial Androids and the Joyful Heart
	[2431592] = { android = { 1662025, 1662026 }, heart = joyfulHeart },
	[2431674] = { android = 1662032, heart = beadedHeart },
	[2432629] = { android = 1662045, heart = beadedHeart },
	[2431975] = { android = 1662035, heart = joyfulHeart },
	[2432032] = { android = 1662036, heart = 1672003 },
	[2432126] = { android = 1662039, heart = lidiumHeart },
	[2432949] = { android = 1662050, heart = lidiumHeart },
	[2433339] = { android = 1662063, heart = lidiumHeart },
	[2433800] = { android = 1662063, heart = lidiumHeart },
	[2432156] = { android = 1662021, heart = beadedHeart },
	[2432157] = { android = 1662022, heart = beadedHeart },
	[2432455] = { android = 1662021, heart = beadedHeart },
	[2432456] = { android = 1662022, heart = beadedHeart },
	[2432215] = { android = 1662041, heart = beadedHeart },
	[2432342] = { android = { 1662043, 1662044 }, heart = joyfulHeart },
	[2433167] = { android = 1662053, heart = lidiumHeart },
	[2433740] = { android = 1662062, heart = lidiumHeart },
}

local function androidFor(coupon: Coupon, user: User): number
	local choice = coupon.android
	if type(choice) == "table" then
		return choice[user.gender + 1] or choice[1]
	end
	return choice
end

-- Trades the coupon for its android and heart in one exchange, or keeps it
function android.redeem(npc: Npc, user: User, item: Item)
	if unavailable[item.id] then
		npc:sayOk("This coupon's android cannot be handed out yet. Please keep the coupon.")
		return
	end
	local coupon = coupons[item.id]
	if coupon == nil then
		npc:sayOk("This coupon holds no android.")
		return
	end
	local robot = androidFor(coupon, user)
	local items: { [number]: number } = { [item.id] = -1, [robot] = 1 }
	if coupon.heart ~= nil then
		items[coupon.heart] = 1
	end
	if not user:exchange(items) then
		npc:sayOk("Please make room in your #bEquip#k tab first.")
		return
	end
	if coupon.heart ~= nil then
		npc:sayOk(`You received #b#t{robot}##k and #b#t{coupon.heart}##k. Equip both in the Android tab of your Equipment window.`)
	else
		npc:sayOk(`You received #b#t{robot}##k. It needs a #bMechanical Heart#k to power on.`)
	end
end

return android
