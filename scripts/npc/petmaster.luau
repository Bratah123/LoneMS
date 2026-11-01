--!strict
-- Cloy, Pet Master, Henesys Park (1012005): evolves a grown pet
local rockOfEvolution = 5380000

local ready = {}
for _, pet in user:pets() do
	if pet.canEvolve and not pet.dead then
		table.insert(ready, pet.sn)
	end
end
if #ready == 0 then
	npc:sayOk("Bring me a grown evolving pet, and I can help it evolve.")
	return
end
if not user:hasItem(rockOfEvolution) then
	npc:sayOk("Your pet is ready, but I need #bThe Rock of Evolution#k to help it evolve.")
	return
end
local chosen = npc:askPet("Which pet should evolve?", ready)
if not npc:askYesNo("The Rock of Evolution will be used up. Shall we begin?") then
	npc:sayOk("Come back when you are ready.")
	return
end
if not user:removeItem(rockOfEvolution) then
	npc:sayOk("You no longer have The Rock of Evolution.")
	return
end
if user:evolvePet(chosen) then
	npc:sayOk("Your pet has evolved!")
else
	user:gainItem(rockOfEvolution)
	npc:sayOk("This pet cannot evolve right now.")
end
