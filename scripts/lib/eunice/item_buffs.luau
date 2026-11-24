--!strict

local offers = {
	{ 2023126, 500000 }, { 2023128, 1000000 }, { 2002017, 5000 },
	{ 2002018, 5000 }, { 2002008, 600 }, { 2002009, 600 }, { 2003555, 1500000 },
}

local function open(speaker: Npc, user: User)
	local choices = {}
	for _, row in offers do
		local id, price = row[1], row[2]
		table.insert(choices, `#i{id}##t{id}# ({itemBuffMinutes(id)} min) #r({price} mesos)#b`)
	end
	local row = offers[speaker:askMenu("Which item buff would you like?\r\n#b", choices) + 1]
	if not user:applyItemEffect(row[1], row[2]) then
		speaker:sayOk("Please check your mesos and whether you can use this potion here.")
	end
end

return { open = open }
