-- First file the toc loads: creates the addon table and its strings. The English strings are
-- the keys themselves. The file in Locales for the client's locale adds a translation for each
-- key it has; a key without one reads as itself.
Nampower = {}

Nampower.L = setmetatable({}, {
	__index = function(_, key)
		return key
	end,
})
