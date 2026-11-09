--!strict
-- Wiz the Librarian (2040052, Npc.wz script library), Helios Tower Library (222020000): the end of 20880, the start of 20881
local cygnus = require("lib/cygnus_advancement")

if cygnus.wiz(npc, user) then
	return
end
npc:sayOk("This library is finally beginning to resemble a normal library.")
