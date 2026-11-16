--!strict
-- Shady Beach (120041900) onUserEnter: the Shade's 38040 copy, else the Luminous augury
if require("lib/shade_maple").shadyBeach(user) then
	return
end
require("lib/luminous_auguries").enterCollection(user, 25592)
