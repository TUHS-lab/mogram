// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#pragma once

namespace Ui::MogramStyle {

namespace details {
inline bool Material3 = true;
} // namespace details

// Set at startup, before creating widgets or caching style metrics.
inline void SetMaterial3(bool enabled) {
	details::Material3 = enabled;
}

[[nodiscard]] inline bool UseMaterial3() {
	return details::Material3;
}

} // namespace Ui::MogramStyle
