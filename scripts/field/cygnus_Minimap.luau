--!strict
-- Forest of Beginning 1 (130030000), a new Noblesse's start field: the creation skills and Kimu's hints
local tutorial = require("lib/cygnus_tutorial")

tutorial.teachCreationSkills(user)
if tutorial.reached(user, tutorial.quest.cityOfEreve) then
	return
end
tutorial.arrivalHints(user)
