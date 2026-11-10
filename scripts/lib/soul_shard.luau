--!strict
-- The boss Soul Shards (Consume 2431655 to 2432579, spec script consume_<id>, String.wz "Collect 10")
-- Each row: the boss's 0259.img souls by summonSoulMobID without tradeBlock / timeLimited, and its Magnificent soul

local soulShard = {}

type Boss = { souls: { number }, magnificent: number? }

local kSoulShardsPerSoul = 10
-- The Magnificent soul's weight out of kSoulWeightTotal, against the rest combined
local kMagnificentWeight = 1
local kSoulWeightTotal = 100

local bosses: { [number]: Boss } = {
	-- Spirit of Rock's Soul Shard, summonSoulMobID 9303077
	[2431655] = { souls = { 2591089, 2591090, 2591091, 2591092, 2591093, 2591094, 2591095 } },
	-- Prison Guard Ani's Soul Shard, summonSoulMobID 9303078
	[2431656] = { souls = { 2591096, 2591097, 2591098, 2591099, 2591100, 2591101, 2591102 } },
	-- Dragon Rider's Soul Shard, summonSoulMobID 9303079
	[2431657] = { souls = { 2591103, 2591104, 2591105, 2591106, 2591107, 2591108, 2591109 } },
	-- Rex's Soul Shard, summonSoulMobID 9303080
	[2431658] = { souls = { 2591110, 2591111, 2591112, 2591113, 2591114, 2591115, 2591116 } },
	-- Mu Gong's Soul Shard, summonSoulMobID 9303081
	[2431659] = { souls = { 2591117, 2591118, 2591119, 2591120, 2591121, 2591122, 2591123 } },
	-- Balrog's Soul Shard, summonSoulMobID 9303082 (Magnificent 9303083)
	[2431660] = {
		souls = { 2591124, 2591125, 2591126, 2591127, 2591128, 2591129, 2591130, 2591131 },
		magnificent = 2591085,
	},
	-- Pink Bean's Soul Shard, summonSoulMobID 9303086 (Magnificent 9303087)
	[2431661] = {
		souls = { 2591140, 2591141, 2591142, 2591143, 2591144, 2591145, 2591146, 2591147 },
		magnificent = 2591087,
	},
	-- Von Leon Soul Shard, summonSoulMobID 9303084 (Magnificent 9303085)
	[2431662] = {
		souls = { 2591132, 2591133, 2591134, 2591135, 2591136, 2591137, 2591138, 2591139 },
		magnificent = 2591086,
	},
	-- Xerxes's Soul Shard, summonSoulMobID 9303088
	[2431709] = { souls = { 2591164, 2591165, 2591166, 2591167, 2591168, 2591169, 2591170 } },
	-- Zakum's Soul Shard, summonSoulMobID 9303089 (Magnificent 9303090)
	[2431710] = {
		souls = { 2591171, 2591172, 2591173, 2591174, 2591175, 2591176, 2591177, 2591178 },
		magnificent = 2591163,
	},
	-- Cygnus's Soul Shard, summonSoulMobID 9303091 (Magnificent 9303092)
	[2431711] = {
		souls = { 2591179, 2591180, 2591181, 2591182, 2591183, 2591184, 2591185, 2591186 },
		magnificent = 2591088,
	},
	-- Ephenia's Soul Shard, summonSoulMobID 9303093
	[2431752] = { souls = { 2591203, 2591204, 2591205, 2591206, 2591207, 2591208, 2591209 } },
	-- Arkarium's Soul Shard, summonSoulMobID 9303094 (Magnificent 9303095)
	[2431753] = {
		souls = { 2591210, 2591211, 2591212, 2591213, 2591214, 2591215, 2591216, 2591217 },
		magnificent = 2591202,
	},
	-- Pianus's Soul Shard, summonSoulMobID 9303096
	[2431895] = { souls = { 2591234, 2591235, 2591236, 2591237, 2591238, 2591239, 2591240 } },
	-- Hilla's Soul Shard, summonSoulMobID 9303097 (Magnificent 9303098)
	[2431896] = {
		souls = { 2591241, 2591242, 2591243, 2591244, 2591245, 2591246, 2591247, 2591248 },
		magnificent = 2591233,
	},
	-- Black Slime's Soul Shard, summonSoulMobID 9303099 (String.wz Mob "High Captain Darkgoo")
	[2431963] = { souls = { 2591265, 2591266, 2591267, 2591268, 2591269, 2591270, 2591271 } },
	-- Magnus's Soul Shard, summonSoulMobID 9303100 (Magnificent 9303101)
	[2431964] = {
		souls = { 2591272, 2591273, 2591274, 2591275, 2591276, 2591277, 2591278, 2591279 },
		magnificent = 2591264,
	},
	-- Murgoth's Soul Shard, summonSoulMobID 9303102 (Magnificent 9303103), no time-limited copies
	[2432138] = {
		souls = { 2591288, 2591289, 2591290, 2591291, 2591292, 2591293, 2591294, 2591295 },
		magnificent = 2591296,
	},
	-- Black Knight's Soul Shard, summonSoulMobID 9303130 (Magnificent 9303135)
	[2432575] = {
		souls = { 2591342, 2591343, 2591344, 2591345, 2591346, 2591347, 2591348, 2591349 },
		magnificent = 2591305,
	},
	-- Mad Mage's Soul Shard, summonSoulMobID 9303131 (Magnificent 9303136)
	[2432576] = {
		souls = { 2591350, 2591351, 2591352, 2591353, 2591354, 2591355, 2591356, 2591357 },
		magnificent = 2591314,
	},
	-- Rampant Cyborg's Soul Shard, summonSoulMobID 9303132 (Magnificent 9303137)
	[2432577] = {
		souls = { 2591358, 2591359, 2591360, 2591361, 2591362, 2591363, 2591364, 2591365 },
		magnificent = 2591323,
	},
	-- Vicious Hunter Soul Shard, summonSoulMobID 9303133 (Magnificent 9303138)
	[2432578] = {
		souls = { 2591366, 2591367, 2591368, 2591369, 2591370, 2591371, 2591372, 2591373 },
		magnificent = 2591332,
	},
	-- Bad Brawler's Soul Shard, summonSoulMobID 9303134 (Magnificent 9303139)
	[2432579] = {
		souls = { 2591374, 2591375, 2591376, 2591377, 2591378, 2591379, 2591380, 2591381 },
		magnificent = 2591341,
	},
}

local function pickSoul(boss: Boss): number
	local magnificent = boss.magnificent
	if magnificent ~= nil and math.random(kSoulWeightTotal) <= kMagnificentWeight then
		return magnificent
	end
	return boss.souls[math.random(#boss.souls)]
end

-- Trades ten of the shard for one of its boss's souls in one exchange, or keeps them
function soulShard.trade(npc: Npc, user: User, item: Item)
	local shard = item.id
	local boss = bosses[shard]
	if boss == nil then
		npc:sayOk("These shards hold no soul.")
		return
	end
	local owned = user:itemCount(shard)
	if owned < kSoulShardsPerSoul then
		npc:sayOk(`You need {kSoulShardsPerSoul} #b#t{shard}##k to trade for a soul. You have {owned}.`)
		return
	end
	local soul = pickSoul(boss)
	if not user:exchange({ [shard] = -kSoulShardsPerSoul, [soul] = 1 }) then
		npc:sayOk("Please make room in your #bUse#k tab first.")
		return
	end
	npc:sayOk(`You traded {kSoulShardsPerSoul} shards for a #b#t{soul}##k.`)
end

return soulShard
