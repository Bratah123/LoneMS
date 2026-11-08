--!strict
-- 25729: the Heliseum Hideout copy where Velderoth arrives second
local pantheon = require("lib/kaiser_pantheon")

return {
	fields = { pantheon.field.hideoutScene },
	returnField = pantheon.field.heliseumHideout,
	-- Five minutes for the scene, then back to the hideout
	timeLimit = 5 * 60,
}
