--!strict
-- Secret Library (922030400), every entry: the shared copy sends a knight on 20881 or 20882 into a private one
local cygnus = require("lib/cygnus_advancement")

if user.instanceId == cygnus.kSharedInstance then
	cygnus.enterSecretLibrary(user)
end
