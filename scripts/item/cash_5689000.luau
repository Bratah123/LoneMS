--!strict
-- Water of Life (518xxxx) and Premium Water of Life (5689000), from CP 269
local dead = {}
for _, pet in user:pets() do
	if pet.dead then
		table.insert(dead, pet.sn)
	end
end
if #dead == 0 then
	npc:sayOk("None of your pets need the Water of Life.")
	return
end
local chosen = npc:askPet("Which pet should drink the Water of Life?", dead)
if not user:revivePet(chosen, item.id) then
	npc:sayOk("This pet cannot be brought back.")
	return
end
user:removeItem(item.id)
npc:sayOk("Your pet is alive again!")
