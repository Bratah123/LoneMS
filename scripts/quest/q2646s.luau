--!strict
-- The Explorer Book and A Maple Leaf (2646), start script: a quest the user starts itself
local dualBlade = require("lib/dual_blade")

local athena = npc:speaker(dualBlade.npc.athenaPierce)
athena:sayNext("Welcome to Maple World, young Dual Blade. Every Explorer who comes to Victoria Island gets a record of their journey from me.")
if not athena:askAccept("Will you take an #bExplorer Book#k to keep the record of your adventures?") then
	athena:sayOk("Come back whenever you like.")
	return
end
if not quest:start() then
	athena:sayOk("You cannot take it right now.")
	return
end
athena:sayOk("Open your quest window and complete the quest to receive it.")
