--!strict
-- Hawkeye (1102112) in the Forest of Beginnings (130030101), the Tranquil Garden (130030104) and 913031003: the 20891 end, else plain talk, the client shows its quests from Quest.wz
local cygnus = require("lib/cygnus_advancement")

if cygnus.wreckHawkeye(npc, user) then
	return
end
npc:sayOk("D'you feel the thunder in yer guts, matey? Ya might just be a Thunder Breaker!")
