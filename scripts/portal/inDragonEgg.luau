--!strict
-- Farm Center (100030300), portal in00: Lush Forest while the Piglet is lost (22005), else the Forest Hall
local evan = require("lib/evan")

if evan.isStarted(user, evan.quest.rescuingThePiglet) and not user:hasItem(evan.item.piglet) then
	evan.dreamSolo(user, evan.field.lushForest)
	user:warp(evan.field.lushForest, "sp")
end
user:warp(evan.field.forestHall, "out00")
