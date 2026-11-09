--!strict
-- Old Book (1104302), Secret Library (922030400): the end of 20881, the start of 20882
local cygnus = require("lib/cygnus_advancement")

if cygnus.oldBook(npc, user) then
	return
end
npc:sayOk("The writing is indecipherable.")
