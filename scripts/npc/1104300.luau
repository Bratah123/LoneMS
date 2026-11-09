--!strict
-- Wightmare (1104300), the Grave of a Wrecked Ship (913031003): the end of 20890, the start of 20891
local cygnus = require("lib/cygnus_advancement")

if cygnus.wightmare(npc, user) then
	return
end
npc:sayOk("Anything to resurrect him...")
