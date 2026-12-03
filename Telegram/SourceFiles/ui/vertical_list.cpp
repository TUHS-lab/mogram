/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "ui/vertical_list.h"

#include "lang/lang_text_entity.h"
#include "ui/widgets/box_content_divider.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/padding_wrap.h"
#include "ui/wrap/vertical_layout.h"

#include "styles/style_layers.h"

namespace Ui {
namespace {

// Mogram: dividers inside nested layouts use their containing card's inset.
[[nodiscard]] int SettingsCardInset(const QWidget *widget) {
	for (; widget; widget = widget->parentWidget()) {
		if (const auto inset = widget->property("mog-group-inset").toInt()) {
			return inset;
		}
	}
	return 0;
}

} // namespace

void AddSkip(not_null<Ui::VerticalLayout*> container) {
	AddSkip(container, st::defaultVerticalListSkip);
}

void AddSkip(not_null<Ui::VerticalLayout*> container, int skip) {
	const auto spacer = container->add(
		object_ptr<Ui::FixedHeightWidget>(container, skip));
	// Mogram: the card painter uses this tag to keep edge spacers outside.
	spacer->setProperty("mog-skip", true);
}

void AddDivider(
		not_null<Ui::VerticalLayout*> container,
		const style::DividerBar &st) {
	const auto inset = SettingsCardInset(container);
	const auto divider = container->add(object_ptr<Ui::BoxContentDivider>(
		container,
		st::boxDividerHeight,
		st), style::margins(0, inset, 0, inset));
	divider->setProperty("mog-break", true);
	divider->setProperty("mog-cut-inset", inset);
}

not_null<Ui::FlatLabel*> AddDividerText(
		not_null<Ui::VerticalLayout*> container,
		rpl::producer<QString> text,
		const style::margins &margins,
		const style::DividerLabel &st,
		RectParts parts) {
	return AddDividerText(
		container,
		std::move(text) | rpl::map(tr::marked),
		margins,
		st,
		parts);
}

not_null<Ui::FlatLabel*> AddDividerText(
		not_null<Ui::VerticalLayout*> container,
		rpl::producer<TextWithEntities> text,
		const style::margins &margins,
		const style::DividerLabel &st,
		RectParts parts) {
	auto label = object_ptr<Ui::FlatLabel>(
		container,
		std::move(text),
		st.label);
	const auto result = label.data();
	const auto inset = SettingsCardInset(container);
	const auto divider = container->add(object_ptr<Ui::DividerLabel>(
		container,
		std::move(label),
		margins,
		st.bar,
		parts), style::margins(0, inset, 0, inset));
	divider->setProperty("mog-break", true);
	divider->setProperty("mog-cut-inset", inset);
	return result;
}

not_null<Ui::FlatLabel*> AddSubsectionTitle(
		not_null<Ui::VerticalLayout*> container,
		rpl::producer<QString> text,
		style::margins addPadding,
		const style::FlatLabel *st) {
	const auto inCard = (SettingsCardInset(container) > 0);
	{
		text = std::move(text) | rpl::map([](QString value) {
			return value.toUpper();
		});
	}
	const auto label = container->add(
		object_ptr<Ui::FlatLabel>(
			container,
			std::move(text),
			st ? *st : st::defaultSubsectionTitle),
		inCard
			? style::margins(
				style::ConvertScale(12),
				style::ConvertScale(14),
				style::ConvertScale(12),
				style::ConvertScale(6))
			: (st::defaultSubsectionTitlePadding + addPadding));
	label->setTextColorOverride(st::windowSubTextFg->c);
	if (inCard) {
		// Mogram: the card background ends before the heading and resumes after it.
		label->setProperty("mog-title", true);
	}
	return label;
}

} // namespace Ui
