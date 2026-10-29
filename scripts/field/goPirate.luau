--!strict
-- The Pirate demo field (1020500). The client plays the scene and sends
-- itself back to the Split Road of Destiny (4000026) when it ends
user:setDirectionMode(true)
if not user:showReservedEffect("Effect/Direction3.img/pirate/Scene1") then
	user:setDirectionMode(false)
	user:warp(4000026)
end
