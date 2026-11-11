--!strict
-- Wrecked Airship 2 (552000040), the cliff on the shore: the Jett follows the red head to node 0
local tutorial = require("lib/jett_tutorial")

if not tutorial.isTutorialJett(user) then
	return
end
tutorial.beginWalk(user)
user:forcedInput("right")
