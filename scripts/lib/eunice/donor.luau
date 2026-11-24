--!strict

local donor = {}

local rows = {
	{ key = "passive_defense", name = "HP +2350, MP +600, Weapon DEF +230, Magic DEF +105, Max HP +2%", cost = 50 },
	{ key = "passive_summon", name = "Summon duration +21%", cost = 100 },
	{ key = "passive_mp", name = "MP consumption -7%", cost = 70 },
	{ key = "passive_mp_hit", name = "Recover 560 MP every 3 hits", cost = 50 },
	{ key = "passive_hp_hit", name = "Recover 560 HP every 3 hits", cost = 90 },
	{ key = "passive_stat", name = "All stats +99", cost = 160 },
	{ key = "passive_meso", name = "Mesos obtained +7%", cost = 70 },
	{ key = "passive_death", name = "EXP lost upon death -7%", cost = 100 },
	{ key = "passive_move", name = "Jump +3, Speed +26", cost = 70 },
	{ key = "passive_drop", name = "Item drop rate +2%", cost = 40 },
	{ key = "passive_recovery", name = "10% chance to recover HP and MP when attacking", cost = 150 },
	{ key = "passive_damage", name = "Damage +9%, Boss Damage +5%", cost = 180 },
	{ key = "passive_att", name = "ATT and Magic ATT +20 and +1 per 20 levels", cost = 120 },
	{ key = "passive_crit", name = "Critical Rate +12%, Minimum Critical Damage +3%", cost = 300 },
	{ key = "passive_def_ignore", name = "Ignore enemy DEF +16%", cost = 80 },
	{ key = "passive_buff", name = "Buff duration +16%", cost = 400 },
	{ key = "passive_exp", name = "EXP rate +14%", cost = 60 },
	{ key = "passive_resist", name = "Status Resistance +9%", cost = 300 },
	{ key = "passive_cool", name = "6% chance to skip a skill cooldown", cost = 200 },
	{ key = "passive_package", name = "All of the above", cost = 2000 },
}

function donor.passives(speaker: Npc, user: User)
	local all = user:hasDonorService("passive_package", "account")
	local everyPassive = true
	local owned = {}
	local choices = {}
	for index, row in rows do
		owned[index] = all or (index == #rows and everyPassive) or user:hasDonorService(row.key, "account")
		everyPassive = everyPassive and owned[index]
		table.insert(choices, `{row.name} #r({if owned[index] then "Owned" else `{row.cost} points`})#b`)
	end
	local index = speaker:askMenu("Choose a permanent passive buff for all your characters on this account.\r\n#b", choices) + 1
	local row = rows[index]
	if row == nil then
		return
	end
	if owned[index] then
		speaker:sayOk("You already own this passive buff.")
		return
	end
	if speaker:askYesNo(`Purchase #b{row.name}#k for #r{row.cost} donation points#k?`) then
		if user:buyDonorService(row.key, "account", row.cost) then
			user:refreshDonorBenefits()
			speaker:sayOk("Your passive buffs have been updated.")
		else
			speaker:sayOk("Please check your donation point balance and your purchased buffs.")
		end
	end
end

return donor
