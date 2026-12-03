# Apply the app's icon themes at the common Qt style mask renderer.
set(mog_icon_renderer "${CMAKE_CURRENT_SOURCE_DIR}/lib_ui/ui/style/style_core_icon.cpp")
set(mog_icon_theme_header "${CMAKE_CURRENT_SOURCE_DIR}/SourceFiles/mogram/ui/mogram_icon_theme.h")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${mog_icon_renderer}")

get_target_property(mog_ui_sources lib_ui SOURCES)
list(FIND mog_ui_sources "${mog_icon_renderer}" mog_renderer_index)
if (mog_renderer_index EQUAL -1)
    message(FATAL_ERROR "Cannot locate the shared icon renderer")
endif()
list(REMOVE_AT mog_ui_sources ${mog_renderer_index})
set_property(TARGET lib_ui PROPERTY SOURCES "${mog_ui_sources}")

file(READ "${mog_icon_renderer}" mog_icon_source)
string(FIND "${mog_icon_source}" "QImage CreateIconMask(" mog_mask_start)
string(FIND "${mog_icon_source}" "QImage ResolveIconMask(" mog_mask_end)
if (mog_mask_start EQUAL -1 OR mog_mask_end EQUAL -1)
    message(FATAL_ERROR "The shared icon renderer no longer exposes its mask loader")
endif()
string(REPLACE "QImage CreateIconMask(" "QImage CreateStockIconMask(" mog_icon_source "${mog_icon_source}")
set(mog_mask_hook [=[
[[nodiscard]] QImage CreateIconMask(
		not_null<const IconMask*> mask,
		int scale,
		bool ignoreDpr = false) {
	using namespace Mogram::IconTheme;
	auto stock = CreateStockIconMask(mask, scale, ignoreDpr);
	const auto variant = Active();
	if (variant == IosTelegram || stock.isNull()) {
		return stock;
	}
	const auto bytes = QByteArray::fromRawData(
		reinterpret_cast<const char*>(mask->data()), mask->size());
	const auto canonical = bytes.startsWith("SVG:")
		? QImage()
		: CreateStockIconMask(mask, 100, true);
	const auto path = Lookup(bytes, canonical, variant);
	if (path.isEmpty()) {
		return stock;
	}
	const auto ratio = stock.devicePixelRatio();
	auto replacement = Render(
		path,
		stock.size(),
		ratio,
		int(ConvertScale(18, scale) * ratio));
	return replacement.isNull() ? std::move(stock) : std::move(replacement);
}

[[nodiscard]] QImage ResolveIconMask(
]=])
string(REPLACE "[[nodiscard]] QImage ResolveIconMask(" "${mog_mask_hook}" mog_icon_source "${mog_icon_source}")
string(PREPEND mog_icon_source "#include \"${mog_icon_theme_header}\"\n")
set(mog_icon_overlay "${CMAKE_CURRENT_BINARY_DIR}/mogram/style_core_icon.cpp")
file(CONFIGURE OUTPUT "${mog_icon_overlay}" CONTENT "${mog_icon_source}" @ONLY)
target_sources(lib_ui PRIVATE "${mog_icon_overlay}")
