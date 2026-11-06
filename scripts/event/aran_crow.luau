--!strict
-- Find the Black Crow! (914022000) of 21301, a private copy with its own Thief Crow
local aran = require("lib/aran")

return {
	fields = { aran.field.findTheBlackCrow },
	returnField = aran.field.snowField3,
	-- Ten minutes for the crow, then back to Snow-covered Field 3
	timeLimit = 10 * 60,
}
