--!strict
-- tuto001 in Limbert's General Store (913070000), collision: the strange man's talk, 20030, on to 913070001
local tutorial = require("lib/mihile_tutorial")

if user.fieldId == tutorial.field.store then
	tutorial.storeExit(user)
end
