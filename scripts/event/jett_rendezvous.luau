--!strict
-- Black Barrier Cave (552000070) of Secret Rendezvous (53244): the meeting with Burke for one Jett
local jett = require("lib/jett")

return {
	fields = { jett.field.rendezvousCave },
	-- 552000070's returnMap, where Han waits for the money
	returnField = jett.field.magatia,
	-- The walk and the talk take two minutes; past this the user is back in Magatia
	timeLimit = 10 * 60,
}
