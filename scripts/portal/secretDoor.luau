--!strict
-- Zenumist Lab 261010000 and Alcadno Lab 261020200, portal secret00
local labs = require("lib/beast_tamer_ossyria_labs")
local ossyria = require("lib/beast_tamer_ossyria")

if portal.field.id == ossyria.field.zenumistHall then
	labs.toVickyCell(user)
end
