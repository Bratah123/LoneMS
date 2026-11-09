--!strict
-- Helios Tower Library (222020000), portal in00: a private Secret Library while 20881 or 20882 runs
local cygnus = require("lib/cygnus_advancement")

if not cygnus.enterSecretLibrary(user) then
	user:message("Only knights on a mission from Ereve may enter the secret room.")
end
