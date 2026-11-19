--!strict
local evolution = require("lib/evolving_system")

if evolution.disguised(user) then
	npc:sayOk("Identification accepted. Proceed to the control device.")
else
	npc:sayOk("Only recognized system monsters may access this sector.")
end
