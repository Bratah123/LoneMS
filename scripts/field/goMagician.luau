--!strict
-- The Magician demo field (1020200). The client plays the scene and sends
-- itself back to the Split Road of Destiny (4000026) when it ends
user:setDirectionMode(true)
if not user:showReservedEffect("Effect/Direction3.img/magician/Scene1") then
	user:setDirectionMode(false)
	user:warp(4000026)
end
