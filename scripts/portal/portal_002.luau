--!strict
-- tuto00 in General Store Yard (913070050), collision: Cygnus and Neinheart, 20034 done, 20035 and its Assailants
local tutorial = require("lib/mihile_tutorial")

if user.fieldId == tutorial.field.backYard then
	tutorial.yardMeeting(user)
end
