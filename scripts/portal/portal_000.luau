--!strict
-- tuto000 in Limbert's General Store (913070000), collision: the pause halfway to the strange man
local tutorial = require("lib/mihile_tutorial")

if user.fieldId == tutorial.field.store then
	tutorial.storeAisle(user)
end
