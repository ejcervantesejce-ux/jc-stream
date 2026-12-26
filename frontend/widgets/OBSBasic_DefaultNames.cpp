/* SPDX-License-Identifier: GPL-2.0-or-later */

#include "OBSBasic.hpp"

#include <OBSApp.hpp>

/* Up to 0.2.0 the language came from the system, so the names given on the first run could be saved in English.
 * This translates them once, and only those that nobody has changed. */
void OBSBasic::TranslateDefaultNames()
{
	constexpr const char *flag = "DefaultNamesTranslated";
	config_t *config = App()->GetUserConfig();

	if (strcmp(App()->GetLocale(), "es-ES") != 0 || config_get_bool(config, "General", flag)) {
		return;
	}

	constexpr std::pair<const char *, const char *> names[] = {
		{"Scene", "Basic.Scene"},
		{"Desktop Audio", "Basic.DesktopDevice1"},
		{"Desktop Audio 2", "Basic.DesktopDevice2"},
		{"Mic/Aux", "Basic.AuxDevice1"},
		{"Mic/Aux 2", "Basic.AuxDevice2"},
		{"Mic/Aux 3", "Basic.AuxDevice3"},
		{"Mic/Aux 4", "Basic.AuxDevice4"},
	};

	for (const auto &[english, key] : names) {
		const char *translated = Str(key);
		OBSSourceAutoRelease source = obs_get_source_by_name(english);
		OBSSourceAutoRelease taken = obs_get_source_by_name(translated);

		if (source && !taken) {
			obs_source_set_name(source, translated);
		}
	}

	config_set_bool(config, "General", flag, true);
	config_save_safe(config, "tmp", nullptr);
}
