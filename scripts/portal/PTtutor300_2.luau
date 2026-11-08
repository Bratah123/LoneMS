--!strict
-- Knights' Chamber (915000300 sec01, 915000301 sec00): the knight standing watch at the door to Ereve
local phantom = require("lib/phantom")

local me = phantom.me

if not phantom.isNewPhantom(user) then
	return
end
phantom.sceneOnce(user, "chamberDoor", {
	me("(A Chief Knight, standing right by the door. Talking my way past him beats knocking him out.)"),
})
