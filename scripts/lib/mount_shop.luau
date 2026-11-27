--!strict
-- Oster's mount shop: every personal mount's riding skill, taught for mesos
local mountShop = {}

local PRICE = 1000000
local PRICE_TEXT = "1,000,000"
local HIGHWAY_PATROL_CAR = 80001078

type Page = { title: string, skills: { number } }

local PAGES: { Page } = {
	{
		title = "Advanced Agent Motorcycle to Bunny Mount",
		skills = {
			80001450, -- Advanced Agent Motorcycle
			80001445, -- Archangel Michael Mount
			80001621, -- Athena's Airship
			80001008, -- Balrog
			80001453, -- BBQ Gigantic Rooster Mount
			80001338, -- Bee Train Mount
			80001561, -- Beginner Convertible Mount
			80001625, -- Beryl's Airship
			80001037, -- Bjorn
			80001005, -- Black Scooter
			80011140, -- Bling Bling Rudolph Sled
			80001508, -- Blue Flame Nightmare Mount
			80001454, -- Blue Pony Mount
			80001021, -- Blue Scooter
			80001324, -- Bouncing Car Mount
			80001320, -- Broadside Mount
			80001348, -- Buddy Mount
			80001082, -- Buffalo
			80001114, -- Bunny Buddy Buggy
			80001326, -- Bunny Mount
		},
	},
	{
		title = "Cake Mount to Double Giant Rabbit Mount",
		skills = {
			80011139, -- Cake Mount
			80001003, -- Charge! Toy Trojan
			80001030, -- Chicken
			80001050, -- Chicken
			80001619, -- Claudine's Airship
			80001127, -- Cretaceous Mount
			80001121, -- Crimson Nightmare
			80001004, -- Croco
			80001029, -- Cygnus Knights Chariot
			80001441, -- Cygnus Snowfield Mount
			80001617, -- Cygnus's Airship
			80001447, -- Devil Lucifer Mount
			80001355, -- Dolphin Mount
			80001230, -- Dong Dong Chiang
			80001221, -- Double Aria Assistant Mount
			80001187, -- Double Bear Hot-Air Balloon Mount
			80001192, -- Double Bear Hot-Air Balloon Mount
			80001582, -- Double Cat Handcart Mount
			80001531, -- Double Donkey Mount
			80001175, -- Double Giant Rabbit Mount
		},
	},
	{
		title = "Double Green Frog Mount to Double Voom Vroom Mushroom Mount",
		skills = {
			80001452, -- Double Green Frog Mount
			80001584, -- Double Jet Boat Mount
			80001144, -- Double Maximus Mount
			80001193, -- Double Maximus Mount
			80001184, -- Double Nightmare Mount
			80001189, -- Double Nightmare Mount
			80001174, -- Double Orange Mushroom Mount
			80001191, -- Double Owl Mount
			80001220, -- Double Phantom Fan Mount
			80001196, -- Double Pink Unicorn Mount
			80001149, -- Double Power Suit Mount
			80001195, -- Double Power Suit Mount
			80001173, -- Double Rabbit Rickshaw Mount
			80001148, -- Double Red Truck Mount
			80001194, -- Double Red Truck Mount
			80001185, -- Double Shinsoo Mount
			80001190, -- Double Shinsoo Mount
			80001183, -- Double Transformed Robot Mount
			80001188, -- Double Transformed Robot Mount
			80001549, -- Double Voom Vroom Mushroom Mount
		},
	},
	{
		title = "Dragon Knight Mount to Gigantic Rooster Mount",
		skills = {
			80001480, -- Dragon Knight Mount
			80001302, -- Dragon Mount
			80001222, -- Dragonoir Mount
			80001552, -- Eagle Mount
			80001343, -- Fairy Wings Mount
			80001533, -- Flower Petal Prop Mount
			80001331, -- Flying Battle Chair Mount
			80011097, -- Flying Battle Chair Mount
			80001400, -- Flying Bed Mount
			80001023, -- Fortune
			80001565, -- Fresh Board Mount
			80001059, -- Frog
			80001310, -- Frog
			80001049, -- Gargoyle
			80001347, -- Gargoyle Mount
			80001623, -- Gelimer's Airship
			80001404, -- Genie Mount
			80001054, -- Giant Rabbit
			80001084, -- Giant Rabbit
			80001336, -- Gigantic Rooster Mount
		},
	},
	{
		title = "Glowy Butterfly Mount to Jr. Tank",
		skills = {
			80001560, -- Glowy Butterfly Mount
			80001156, -- Great Horse Onikageh
			80011129, -- Gyrocopter Mount
			80001510, -- Happy New Year! Mount
			80011098, -- Hekaton's Fist Mount
			80001554, -- Helicopter Mount
			80001353, -- Hellhound Mount
			80001503, -- Hidden Balrog Mount
			80001078, -- Highway Patrol Car
			80001444, -- Hilla Snowfield Mount
			80001304, -- Hog
			80001492, -- Honey Butterfly Mount
			80001166, -- Honey Train
			80001182, -- Hoshotsuki Kage
			80001490, -- Hot Air Balloon O Mount
			80001491, -- Hot Air Balloon X Mount
			80001505, -- I'm Late! Mount
			80001131, -- Infernal Mutt
			80011127, -- Jet Boat Mount
			80001109, -- Jr. Tank
		},
	},
	{
		title = "Junior Board Mount to Miwok Hog Mount",
		skills = {
			80001566, -- Junior Board Mount
			80001057, -- Law Officer
			80001020, -- Leonardo the Lion
			80001045, -- Lion
			80001289, -- Lord Pirate Prisoner Mount
			80001294, -- Lord Pirate Prisoner Mount
			80001627, -- Lotus's Airship
			80001032, -- Low Rider
			80001047, -- Low Rider
			80011027, -- LV Donkey Mount
			80001124, -- M.S.S. Awesome
			80001482, -- Magic Broom Mount
			80001568, -- Master Board Mount
			80001225, -- Maximus Mount
			80001180, -- Mighty Fox Haku
			80001307, -- Mimiana
			80001308, -- Mimio
			80011157, -- Mini Black Heaven
			80001011, -- Mist Balrog
			80001090, -- Miwok Hog Mount
		},
	},
	{
		title = "Mothership to Owl",
		skills = {
			80001052, -- Mothership
			80001018, -- Motorcycle
			80011148, -- Mystical Ram Mount
			80001062, -- Napolean Mount
			80001435, -- Naver Hat
			80001440, -- Neinheart Snowfield Mount
			80001564, -- New Board Mount
			80001014, -- Nightmare
			80001007, -- Nimbus Cloud
			80001058, -- Nina's Pentacle
			80001413, -- Nina's Pentacle Mount
			80001449, -- Novice Agent Spaceship
			80011096, -- Old Battleship Mount
			80001013, -- Orange Mushroom
			80001442, -- Orchid Snowfield Mount
			80001053, -- OS3A Machine
			80001088, -- OS4 Shuttle
			80001015, -- Ostrich
			80001031, -- Owl
			80001051, -- Owl
		},
	},
	{
		title = "Panda Mount to Red Airplane",
		skills = {
			80001112, -- Panda Mount
			80001550, -- Panda Mount
			80001327, -- Pelican Mount
			80001258, -- Permanent Black Bean Balloon Mount
			80011135, -- Permanent Canoe Mount
			80011137, -- Permanent Feline Pirate Ship
			80011134, -- Permanent Hot-Air Balloon Mount
			80011136, -- Permanent Minicopter Mount
			80001257, -- Permanent Pink Bean Balloon Mount
			80001016, -- Pink Bear Hot-Air Balloon
			80001006, -- Pink Scooter
			80001292, -- Planet B612 Mount
			80001113, -- Portly Penguin
			80001019, -- Power Suit
			80001569, -- Prime Board Mount
			80001421, -- Pumpkin Carriage Mount
			80001056, -- Rabbit Rickshaw
			80001083, -- Rabbit Rickshaw
			80001009, -- Race Kart
			80001028, -- Red Airplane
		},
	},
	{
		title = "Red Draco to Small Rabbit",
		skills = {
			80001306, -- Red Draco
			80001333, -- Red Sandstorm Mount
			80001048, -- Red Truck
			80001111, -- Rex's Hyena
			80001319, -- Rex's Hyena
			80001562, -- Rising Sports Car Mount
			80001398, -- Romantic Spring Mount
			80001179, -- Sacred Horse Onikageh
			80001022, -- Santa Sled
			80001567, -- Senior Board Mount
			80001290, -- Shaken Wooden Horse Mount
			80001295, -- Shaken Wooden Horse Mount
			80001570, -- Shining Balloon Mount
			80001571, -- Shining Balloon Mount
			80001572, -- Shining Balloon Mount
			80001012, -- Shinjo
			80001309, -- Shinjo
			80001305, -- Silver Mane
			80001419, -- Skateboard Mount
			80001055, -- Small Rabbit
		},
	},
	{
		title = "Soaring Owl to Unicorn Mount",
		skills = {
			80001291, -- Soaring Owl
			80001563, -- Soaring Sports Car Mount
			80001163, -- Spaceship
			80001038, -- Speedy Cygnus Knights Chariot
			80001033, -- Spiegelmann's Hot Air Balloon
			80001157, -- Spirit Fox Haku
			80001061, -- Spirit Viking
			80001316, -- Stage 1 Dragon
			80001317, -- Stage 2 Dragon
			80001318, -- Stage 3 Dragon
			80011128, -- Submarine Mount
			80001208, -- The Decapatruck
			80001411, -- The Decapatruck Mount
			80001137, -- The Shadow Owl
			80001017, -- Transformed Robot
			80001060, -- Turtle
			80001311, -- Turtle
			80001046, -- Unicorn
			80001039, -- Unicorn Mount
			80001300, -- Unicorn Mount
		},
	},
	{
		title = "Unlucky Buddy Mount to ZD Tiger",
		skills = {
			80001153, -- Unlucky Buddy Mount
			80001423, -- Vellum Mount
			80001451, -- Veteran Agent Power Suit
			80011094, -- Water Scooter Mount
			80001312, -- Werewolf
			80001313, -- Werewolf
			80001314, -- Werewolf
			80001315, -- Werewolf
			80001443, -- White Mage Snowfield Mount
			80001484, -- Wing Boots Mount
			80001026, -- Witch's Broomstick
			80001027, -- Wooden Airplane
			80001025, -- Yeti
			80001557, -- Your Highness Mount
			80001010, -- ZD Tiger
		},
	},
}

local function choosePage(speaker: Npc): Page
	local titles = {}
	for _, page in PAGES do
		table.insert(titles, page.title)
	end
	return PAGES[speaker:askMenu(
		`I can teach you to ride any mount for #b{PRICE_TEXT} mesos#k each, and you keep it for good. The #s{HIGHWAY_PATROL_CAR}# #b#q{HIGHWAY_PATROL_CAR}##k seats three party members beside you.\r\nWhich mounts would you like to see?#b`,
		titles
	) + 1]
end

local function chooseSkill(speaker: Npc, page: Page): number
	local choices = {}
	for _, skill in page.skills do
		table.insert(choices, `#s{skill}# #q{skill}#`)
	end
	return page.skills[speaker:askMenu("Which mount would you like to learn?#b", choices) + 1]
end

function mountShop.open(speaker: Npc, user: User)
	local skill = chooseSkill(speaker, choosePage(speaker))
	if user:skillLevel(skill) > 0 then
		speaker:sayOk(`You can already ride the #b#q{skill}##k.`)
		return
	end
	if not speaker:askYesNo(`Learn to ride the #s{skill}# #b#q{skill}##k for #b{PRICE_TEXT} mesos#k?`) then
		speaker:sayOk("Come back when you find a mount you like.")
		return
	end
	if user.money < PRICE then
		speaker:sayOk(`You need #b{PRICE_TEXT} mesos#k to learn a mount.`)
		return
	end
	if not user:exchange({}, -PRICE) then
		speaker:sayOk(`You need #b{PRICE_TEXT} mesos#k to learn a mount.`)
		return
	end
	if not user:teachSkill(skill, 1, 1) then
		user:exchange({}, PRICE)
		speaker:sayOk(`I cannot teach you the #b#q{skill}##k right now. Your mesos are returned.`)
		return
	end
	speaker:sayOk(`You can now ride the #s{skill}# #b#q{skill}##k.`)
end

return mountShop
