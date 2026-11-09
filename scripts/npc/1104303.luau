--!strict
-- Cygnus Chief Knight (1104303), spawned in the Secret Library (922030400): the end of 20882, the start of 20883
local cygnus = require("lib/cygnus_advancement")

if cygnus.bookChiefKnight(npc, user) then
	return
end
npc:sayOk("We may count ourselves one knight richer.")
