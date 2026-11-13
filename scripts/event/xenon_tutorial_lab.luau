--!strict
-- The Xenon tutorial's experiment (931050920) for one new Xenon
local tutorial = require("lib/xenon_tutorial")

local part = tutorial.parts.lab

return {
	fields = part.fields,
	returnField = part.returnField,
}
