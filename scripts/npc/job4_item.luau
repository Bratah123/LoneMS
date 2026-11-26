--!strict
-- Chief Tatamo (2081000), Leafre: Dragon Moss Extract for Towards the Sky 2 (3759) and the Magic Seed sale
local dragonRider = require("lib/dragon_rider")

local extract = dragonRider.item.dragonMossExtract
local seed = dragonRider.item.magicSeed
local price = dragonRider.rules.magicSeedPrice

local function giveExtract()
	if user:questState(dragonRider.quest.towardsSky2) ~= 1 or user:hasItem(extract) then
		npc:sayOk("I'm sorry, I can't give you Dragon Moss Extract at the moment.")
		return
	end
	npc:sayNext("So, have you progressed in the investigation of the Dragon Rider?")
	npc:sayNext("What? You met #bMatada#k? Well, well. I suppose he's finally come home after traveling the world.")
	npc:sayNext("To pursue the Dragon Rider, I have to be able to fly... For that, I need the #bDragon Moss Extract#k.", { playerSpeaks = true })
	npc:sayNext("The Dragon Moss Extract? It's an ingredient of the Halflingers' medicine. I'll give you some, but are you sure it will let you fly?")
	npc:sayNext("Yes. Matada said it's the key ingredient of a potion for flying.", { playerSpeaks = true })
	if not user:exchange({ [extract] = 1 }) then
		npc:sayOk("Please make some room in your Etc inventory.")
		return
	end
	npc:sayOk("Here it is. I hope you knock some sense into that Dragon Rider!")
end

local function sellSeeds()
	local most = user.money // price
	if most <= 0 then
		npc:sayOk(`You don't have enough mesos. Come back when you have at least #b{price} mesos#k.`)
		return
	end
	local count = npc:askNumber(
		`#b#t{seed}##k is precious, but I'll sell it to you for #b{price} mesos#k each. How many would you like?`,
		1,
		1,
		most
	)
	if count < 1 or count > most then
		return
	end
	if not npc:askYesNo(`Buying #b{count} #t{seed}##k will cost you #b{count * price} mesos#k. Are you sure?`) then
		return
	end
	if not user:exchange({ [seed] = count }, -count * price) then
		npc:sayOk("Please make some room in your Etc inventory.")
		return
	end
	npc:sayOk("See you again.")
end

local choice = npc:askMenu("...Can I help you?", {
	"Find the ingredient for the flying potion (Dragon Moss Extract)",
	`Buy the #t{seed}#`,
})
if choice == 0 then
	giveExtract()
elseif choice == 1 then
	sellSeeds()
end
