// This file is part of Mogram, https://github.com/TUHS-lab/mogram
// (c) 2026 @tuhss (https://t.me/tuhss). GPLv3 with the attribution term
// of MOGRAM_NOTICE.md (section 7(b)): keep this notice when copying.
// mogram-id: e9bf76ba
// Mogram: экраны истории (удалённые, правки, список чатов) и редактор фильтров.
#include "mogram/history/mogram_history.h"
#include "mogram/lang/mogram_lang.h"
#include <map>
#include <set>
#include "ui/boxes/confirm_box.h"
#include "ui/painter.h"
#include "mogram/plugins/mogram_plugin_install.h"
#include "mogram/ui/mogram_box_parts.h"
#include "base/unixtime.h"
#include "lang/lang_keys.h"

#include "mogram/settings/mogram_settings.h"

#include "api/api_common.h"
#include "apiwrap.h"
#include "base/platform/base_platform_info.h"
#include "data/data_thread.h"
#include "data/data_peer.h"
#include "data/data_channel.h"
#include "data/data_user.h"
#include "data/data_chat.h"
#include "history/history.h"
#include "history/history_item.h"
#include "ui/widgets/popup_menu.h"
#include "ui/text/text_entity.h"
#include "window/window_peer_menu.h"
#include "styles/style_menu_icons.h"
#include <QtCore/QTimer>
#include <QtGui/QGuiApplication>
#include <QtGui/QClipboard>
#include "data/data_session.h"
#include "main/main_session.h"
#include "ui/layers/generic_box.h"
#include "ui/vertical_list.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/checkbox.h"
#include "ui/widgets/fields/input_field.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/vertical_layout.h"
#include "ui/wrap/slide_wrap.h"
#include "ui/widgets/popup_menu.h"
#include "styles/style_dialogs.h"
#include "window/window_session_controller.h"
#include "styles/style_boxes.h"
#include "styles/style_layers.h"
#include "styles/style_widgets.h"

#include <QtCore/QDateTime>
#include <QtCore/QPointer>

#include <algorithm>

namespace Mogram::History {
namespace {

constexpr auto kPageSize = 50;

[[nodiscard]] QString U(const char *text) {
	return QString::fromUtf8(text);
}

[[nodiscard]] QString PeerTitle(
		not_null<Main::Session*> session,
		uint64 id) {
	if (const auto peer = session->data().peerLoaded(PeerId(id))) {
		return peer->name();
	}
	return U(Mogram::Lang::Tr("Чат ")) + QString::number(id);
}

[[nodiscard]] QString FormatTime(int32 time) {
	return QDateTime::fromSecsSinceEpoch(time).toString(
		u"dd.MM.yyyy HH:mm"_q);
}

struct PageState {
	int32 cursorEvent = 0;
	int64 cursorId = 0;
	uint64 cursorPeer = 0;
	int64 cursorRevision = 0;
	int generation = 0;
	std::optional<QString> newer;
	bool loading = false;
	bool finished = false;
};

struct HistoryFilter {
	int period = 0; // 0 все, 1 сутки, 2 неделя, 3 месяц.
	int type = 0;   // 0 все, 1 фото, 2 видео, 3 голосовые, 4 кружки, 5 файлы.
	QString text;
};

using Key = std::pair<uint64, int64>;

struct Selection {
	std::set<Key> picked;
	std::map<Key, Fn<void(bool)>> setters;
	std::map<Key, Fn<void()>> removers;

	void remove(const Key &key) {
		const auto i = removers.find(key);
		if (i != removers.end() && i->second) {
			i->second();
		}
	}
	rpl::event_stream<> changed;

	void set(const Key &key, bool on) {
		if (on) {
			picked.insert(key);
		} else {
			picked.erase(key);
		}
		changed.fire({});
	}
};

// Карточка в стиле окна «Плагины»: скруглённая подложка, поля, анимация скрытия.
struct CardParts {
	not_null<Ui::VerticalLayout*> card;
	Fn<void()> collapse;
};

[[nodiscard]] CardParts AddCard(not_null<Ui::VerticalLayout*> parent) {
	const auto slot = parent->add(
		object_ptr<Ui::VerticalLayout>(parent),
		QMargins(style::ConvertScale(14), style::ConvertScale(4), style::ConvertScale(14), style::ConvertScale(4)),
		style::al_justify);
	const auto card = slot->add(
		object_ptr<Ui::VerticalLayout>(slot),
		QMargins(),
		style::al_justify);
	card->paintOn([=](QPainter &p) {
		auto hq = PainterHighQualityEnabler(p);
		p.setPen(Qt::NoPen);
		p.setBrush(st::windowBg);
		const auto radius = BoxParts::SurfaceRadius(22);
		p.drawRoundedRect(card->rect(), radius, radius);
	});
	slot->show();
	card->show();
	// Ряды добавляются позже общей раскладки: задаём ширину сами.
	const auto available = parent->width() - 28;
	if (available > 0) {
		slot->resizeToWidth(available);
	}
	return {
		.card = card,
		.collapse = [=] { slot->clear(); },
	};
}

// Круглый переключатель выбора в правом верхнем углу карточки.
not_null<Ui::AbstractButton*> AddCheck(
		not_null<Ui::RpWidget*> card,
		bool initial,
		Fn<void(bool)> changed,
		Fn<void(Fn<void(bool)>)> exposeSetter) {
	const auto button = Ui::CreateChild<Ui::AbstractButton>(card.get());
	button->resize(30, 30);
	button->setPointerCursor(true);
	const auto on = std::make_shared<bool>(initial);
	button->paintRequest(
	) | rpl::on_next([=] {
		auto p = QPainter(button);
		auto hq = PainterHighQualityEnabler(p);
		const auto rect = QRectF(button->rect()).adjusted(3, 3, -3, -3);
		if (*on) {
			p.setPen(Qt::NoPen);
			p.setBrush(st::windowActiveTextFg);
			p.drawEllipse(rect);
			auto pen = QPen(QColor(255, 255, 255), 2.2);
			pen.setCapStyle(Qt::RoundCap);
			pen.setJoinStyle(Qt::RoundJoin);
			p.setPen(pen);
			p.setBrush(Qt::NoBrush);
			p.drawLine(QPointF(9.5, 15.5), QPointF(13.5, 19.5));
			p.drawLine(QPointF(13.5, 19.5), QPointF(21, 11));
		} else {
			p.setPen(QPen(QColor(255, 255, 255, 90), 1.6));
			p.setBrush(Qt::NoBrush);
			p.drawEllipse(rect);
		}
	}, button->lifetime());
	const auto apply = [=](bool value) {
		*on = value;
		button->update();
	};
	button->setClickedCallback([=] {
		const auto value = !*on;
		apply(value);
		changed(value);
	});
	exposeSetter(apply);
	card->widthValue(
	) | rpl::on_next([=](int width) {
		button->move(width - 14 - button->width(), 12);
	}, button->lifetime());
	return button;
}

// Ряд кнопок равной ширины.
not_null<Ui::RpWidget*> AddButtonsRow(
		not_null<Ui::VerticalLayout*> parent,
		std::vector<not_null<Ui::RoundButton*>> buttons) {
	const auto row = parent->add(
		object_ptr<Ui::RpWidget>(parent),
		QMargins(style::ConvertScale(14), style::ConvertScale(4), style::ConvertScale(14), style::ConvertScale(4)));
	for (const auto button : buttons) {
		button->setParent(row);
		button->show();
	}
	row->resize(row->width(), buttons.front()->height());
	row->widthValue(
	) | rpl::on_next([=](int width) {
		const auto count = int(buttons.size());
		const auto skip = 8;
		const auto each = std::max((width - skip * (count - 1)) / count, 40);
		auto left = 0;
		for (const auto button : buttons) {
			button->setFullWidth(each);
			button->moveToLeft(left, 0);
			left += each + skip;
		}
	}, row->lifetime());
	return row;
}

// Шапка окна: закрыть слева, заголовок по центру.
void AddHeader(
		not_null<Ui::GenericBox*> box,
		not_null<Ui::VerticalLayout*> content,
		const QString &title) {
	const auto header = content->add(
		object_ptr<Ui::RpWidget>(content),
		QMargins(style::ConvertScale(10), style::ConvertScale(10), style::ConvertScale(10), style::ConvertScale(6)));
	header->resize(header->width(), 40);
	const auto close = Plugins::MakeHeaderButton(
		header,
		true,
		[=] { box->closeBox(); });
	const auto label = Ui::CreateChild<Ui::FlatLabel>(
		header,
		title,
		st::boxTitle);
	header->widthValue(
	) | rpl::on_next([=](int width) {
		close->move(0, (header->height() - close->height()) / 2);
		label->resizeToNaturalWidth(width - 2 * (close->width() + 8));
		label->move(
			(width - label->width()) / 2,
			(header->height() - label->height()) / 2);
	}, header->lifetime());
}

void ConfirmAndRun(
		not_null<Window::SessionController*> controller,
		const QString &text,
		const QString &button,
		Fn<void()> run) {
	controller->show(Box([=](not_null<Ui::GenericBox*> confirm) {
		Ui::ConfirmBox(confirm, {
			.text = text,
			.confirmed = [=](Fn<void()> close) {
				run();
				close();
			},
			.confirmText = button,
		});
	}));
}

void AddTextDiff(
		not_null<Ui::VerticalLayout*> card,
		const QString &previous,
		const QString &current) {
	if (previous == current) {
		card->add(
			object_ptr<Ui::FlatLabel>(
				card,
				U(Mogram::Lang::Tr("Текст не изменился")),
				st::boxLabel),
			QMargins(
				style::ConvertScale(14), style::ConvertScale(8),
				style::ConvertScale(14), style::ConvertScale(10)));
		return;
	}
	static const auto lineStyle = [] {
		auto result = st::boxLabel;
		result.style.font = result.style.font->monospace();
		result.textFg = st::windowFg;
		return result;
	}();
	const auto before = previous.isEmpty() ? QStringList() : previous.split(u'\n');
	const auto after = current.isEmpty() ? QStringList() : current.split(u'\n');
	const auto beforeCount = int(before.size());
	const auto afterCount = int(after.size());
	const auto inset = style::ConvertScale(10);
	const auto number = QString::number(std::max(beforeCount, afterCount));
	const auto column = std::max(style::ConvertScale(28),
		lineStyle.style.font->width(number) + inset);
	const auto marker = style::ConvertScale(22);
	const auto vertical = style::ConvertScale(3);
	const auto lines = card->add(
		object_ptr<Ui::VerticalLayout>(card),
		QMargins(inset, style::ConvertScale(7), inset, inset),
		style::al_justify);
	const auto append = [&](QChar sign, int left, int right, const QString &text) {
		const auto row = lines->add(
			object_ptr<Ui::VerticalLayout>(lines),
			QMargins(),
			style::al_justify);
		const auto label = row->add(
			object_ptr<Ui::FlatLabel>(
				row,
				text.isEmpty() ? QString(1, u' ') : text,
				lineStyle),
			QMargins(2 * column + marker, vertical, style::ConvertScale(6), vertical));
		label->setSelectable(true);
		label->setBreakEverywhere(true);
		row->paintOn([=](QPainter &p) {
			p.fillRect(row->rect(), st::boxBg);
			const auto changed = sign != u' ';
			const auto accent = sign == u'-'
				? st::statisticsChartLineRed
				: st::statisticsChartLineGreen;
			const auto gutter = QRect(0, 0, 2 * column, row->height());
			p.fillRect(gutter, st::windowBgOver);
			if (changed) {
				auto wash = accent->c;
				wash.setAlphaF(0.17);
				p.fillRect(row->rect(), wash);
				wash.setAlphaF(0.19);
				p.fillRect(QRect(left ? 0 : column, 0, column, row->height()), wash);
			}
			p.setFont(lineStyle.style.font->f);
			p.setPen(st::windowSubTextFg->c);
			const auto y = vertical + lineStyle.style.font->ascent;
			const auto drawNumber = [&](int index, int start) {
				if (index) {
					const auto number = QString::number(index);
					p.drawText(start + (column - lineStyle.style.font->width(number)) / 2,
						y, number);
				}
			};
			drawNumber(left, 0);
			drawNumber(right, column);
			if (changed) {
				p.setPen(accent->c);
				p.drawText(2 * column + style::ConvertScale(7), y, QString(1, sign));
			}
		});
		row->show();
	};
	const auto width = afterCount + 1;
	const auto bounded = (int64(beforeCount + 1) * width <= 100000);
	auto lcs = std::vector<int>(bounded ? (beforeCount + 1) * width : 0);
	const auto length = [&](int oldLine, int newLine) -> int& {
		return lcs[oldLine * width + newLine];
	};
	if (bounded) {
		for (auto oldLine = beforeCount - 1; oldLine >= 0; --oldLine) {
			for (auto newLine = afterCount - 1; newLine >= 0; --newLine) {
				length(oldLine, newLine) = (before[oldLine] == after[newLine])
					? 1 + length(oldLine + 1, newLine + 1)
					: std::max(length(oldLine + 1, newLine), length(oldLine, newLine + 1));
			}
		}
	}
	auto oldLine = 0;
	auto newLine = 0;
	while (oldLine < beforeCount || newLine < afterCount) {
		if (bounded && oldLine < beforeCount && newLine < afterCount
			&& before[oldLine] == after[newLine]) {
			append(u' ', oldLine + 1, newLine + 1, before[oldLine]);
			++oldLine;
			++newLine;
		} else if (oldLine < beforeCount
			&& (!bounded || newLine == afterCount
				|| length(oldLine + 1, newLine) >= length(oldLine, newLine + 1))) {
			append(u'-', oldLine + 1, 0, before[oldLine]);
			++oldLine;
		} else {
			append(u'+', 0, newLine + 1, after[newLine]);
			++newLine;
		}
	}
	// The card already has a width when an asynchronous page adds the diff.
	// Justified children need an initial resize to lay out their rows.
	const auto available = card->widthNoMargins() - 2 * inset;
	if (available > 0) {
		lines->resizeToWidth(available);
	}
	lines->show();
}

void HistoryBox(
		not_null<Ui::GenericBox*> box,
		not_null<Window::SessionController*> controller,
		uint64 peerId,
		Kind kind,
		int64 messageId,
		HistoryFilter filter = {}) {
	const auto session = &controller->session();
	const auto store = &StoreFor(session);
	const auto deleted = (kind == Kind::Deleted);
	Plugins::RoundedWindow(box);
	const auto content = box->verticalLayout();
	AddHeader(
		box,
		content,
		messageId
			? U(Mogram::Lang::Tr("Прежние версии"))
			: deleted
			? (peerId ? U(Mogram::Lang::Tr("Удалённые")) : U(Mogram::Lang::Tr("Удалённые везде")))
			: U(Mogram::Lang::Tr("История правок")));
	const auto selection = std::make_shared<Selection>();
	auto search = static_cast<Ui::InputField*>(nullptr);
	if (!messageId && deleted) {
		search = content->add(
			object_ptr<Ui::InputField>(
				content,
				st::defaultInputField,
				Ui::InputField::Mode::NoNewlines,
				rpl::single(U(Mogram::Lang::Tr("Поиск по удалённым")))),
			st::boxPadding);
		search->setText(filter.text);

		const auto periods = std::vector<QString>{
			U(Mogram::Lang::Tr("За всё время")), U(Mogram::Lang::Tr("За сутки")), U(Mogram::Lang::Tr("За неделю")), U(Mogram::Lang::Tr("За месяц")) };
		const auto types = std::vector<QString>{
			U(Mogram::Lang::Tr("Все типы")), U(Mogram::Lang::Tr("Фото")), U(Mogram::Lang::Tr("Видео")), U(Mogram::Lang::Tr("Голосовые")),
			U(Mogram::Lang::Tr("Кружки")), U(Mogram::Lang::Tr("Файлы")) };
		const auto periodButton = Ui::CreateChild<Ui::RoundButton>(
			content.get(),
			rpl::single(periods[filter.period] + U(" ▾")),
			st::dialogsPickCancel);
		const auto typeButton = Ui::CreateChild<Ui::RoundButton>(
			content.get(),
			rpl::single(types[filter.type] + U(" ▾")),
			st::dialogsPickCancel);
		AddButtonsRow(content, { periodButton, typeButton });
		const auto reopen = [=](HistoryFilter next) {
			next.text = search->getLastText().trimmed();
			box->closeBox();
			controller->show(Box(
				HistoryBox,
				controller,
				peerId,
				kind,
				messageId,
				next));
		};
		const auto pick = [=](
				not_null<Ui::RoundButton*> button,
				const std::vector<QString> &names,
				Fn<HistoryFilter(int)> make) {
			button->setClickedCallback([=] {
				const auto menu = Ui::CreateChild<Ui::PopupMenu>(
					button.get(),
					st::popupMenuWithIcons);
				for (auto i = 0; i != int(names.size()); ++i) {
					menu->addAction(names[i], [=] { reopen(make(i)); });
				}
				menu->popup(QCursor::pos());
			});
		};
		pick(periodButton, periods, [=](int i) {
			auto next = filter;
			next.period = i;
			return next;
		});
		pick(typeButton, types, [=](int i) {
			auto next = filter;
			next.type = i;
			return next;
		});

		const auto selectAll = Ui::CreateChild<Ui::RoundButton>(
			content.get(),
			rpl::single(U(Mogram::Lang::Tr("Выбрать всё"))),
			st::dialogsPickButton);
		const auto removePicked = Ui::CreateChild<Ui::RoundButton>(
			content.get(),
			rpl::single(U(Mogram::Lang::Tr("Удалить (0)"))),
			st::dialogsPickDanger);
		const auto clearAll = Ui::CreateChild<Ui::RoundButton>(
			content.get(),
			rpl::single(U(Mogram::Lang::Tr("Очистить"))),
			st::dialogsPickCancel);
		AddButtonsRow(content, { selectAll, removePicked, clearAll });
		selectAll->setClickedCallback([=] {
			for (const auto &[key, setter] : selection->setters) {
				setter(true);
				selection->picked.insert(key);
			}
			selection->changed.fire({});
		});
		selection->changed.events(
		) | rpl::on_next([=] {
			removePicked->setText(rpl::single(
				U(Mogram::Lang::Tr("Удалить (%1)")).arg(selection->picked.size())));
		}, box->lifetime());
		removePicked->setClickedCallback([=] {
			if (selection->picked.empty()) {
				return;
			}
			const auto count = selection->picked.size();
			ConfirmAndRun(
				controller,
				U(Mogram::Lang::Tr("Удалить выбранные сообщения из истории (%1)?")).arg(count),
				U(Mogram::Lang::Tr("Удалить")),
				[=] {
					for (const auto &key : selection->picked) {
						store->removeOne(key.first, key.second);
						selection->remove(key);
						selection->setters.erase(key);
					}
					selection->picked.clear();
					selection->changed.fire({});
				});
		});
		clearAll->setClickedCallback([=] {
			ConfirmAndRun(
				controller,
				peerId
					? U(Mogram::Lang::Tr("Очистить все удалённые сообщения этого чата?"))
					: U(Mogram::Lang::Tr("Очистить все удалённые сообщения из всех чатов?")),
				U(Mogram::Lang::Tr("Очистить")),
				[=] {
					if (peerId) {
						store->clearPeer(peerId);
					} else {
						store->clearAll();
					}
					box->closeBox();
				});
		});
	}

	if (!deleted && !messageId
		&& !Settings::Bool(u"history.save_edited"_q)) {
		const auto enable = Ui::CreateChild<Ui::RoundButton>(
			content.get(),
			rpl::single(U(Mogram::Lang::Tr("Сохранять прошлые версии правок"))),
			st::dialogsPickButton);
		AddButtonsRow(content, { enable });
		enable->setClickedCallback([=] {
			Settings::SetBool(u"history.save_edited"_q, true);
			enable->hide();
		});
	}

	const auto emptyWrap = content->add(
		object_ptr<Ui::SlideWrap<Ui::FlatLabel>>(
			content,
			object_ptr<Ui::FlatLabel>(
				content,
				U(Mogram::Lang::Tr("Загрузка...")),
				st::boxLabel),
			QMargins(style::ConvertScale(24), style::ConvertScale(12), style::ConvertScale(24), style::ConvertScale(12))));
	const auto empty = emptyWrap->entity();
	emptyWrap->toggle(true, anim::type::instant);
	const auto list = content->add(
		object_ptr<Ui::VerticalLayout>(content),
		QMargins(),
		style::al_justify);
	const auto state = std::make_shared<PageState>();
	const auto mark = Settings::String(u"history.mark"_q);
	const auto weakList = QPointer<Ui::VerticalLayout>(list);
	const auto weakEmpty = QPointer<Ui::FlatLabel>(empty);
	const auto sinceEvent = !filter.period
		? 0
		: int32(base::unixtime::now()
			- ((filter.period == 1)
				? 86400
				: (filter.period == 2)
				? 7 * 86400
				: 30 * 86400));
	const auto mediaLike = [&] {
		switch (filter.type) {
		case 1: return tr::lng_in_dlg_photo(tr::now) + u"%"_q;
		case 2: return tr::lng_in_dlg_video(tr::now) + u"%"_q;
		case 3: return tr::lng_in_dlg_audio(tr::now) + u"%"_q;
		case 4: return tr::lng_in_dlg_video_message(tr::now) + u"%"_q;
		case 5: return tr::lng_in_dlg_file(tr::now) + u"%"_q;
		}
		return QString();
	}();

	const auto moreWrap = content->add(
		object_ptr<Ui::SlideWrap<Ui::VerticalLayout>>(
			content,
			object_ptr<Ui::VerticalLayout>(content)),
		QMargins(),
		style::al_justify);
	const auto more = Ui::CreateChild<Ui::RoundButton>(
		moreWrap->entity(),
		rpl::single(U(Mogram::Lang::Tr("Показать ещё"))),
		st::dialogsPickCancel);
	AddButtonsRow(moreWrap->entity(), { more });
	moreWrap->toggle(false, anim::type::instant);

	const auto loadMore = [=] {
		if (state->loading || state->finished) {
			return;
		}
		state->loading = true;
		const auto generation = state->generation;
		const auto query = search ? search->getLastText().trimmed() : QString();
		store->loadPage(PageQuery{
			.peer = peerId,
			.kind = kind,
			.id = messageId,
			.beforeEvent = state->cursorEvent,
			.beforeId = state->cursorId,
			.beforePeer = state->cursorPeer,
			.beforeRevision = state->cursorRevision,
			.since = sinceEvent,
			.mediaLike = mediaLike,
			.text = query,
			.limit = kPageSize + 1,
		}, [=](std::vector<Snapshot> rows) {
			if (!weakList || !weakEmpty || state->generation != generation) {
				return;
			}
			state->loading = false;
			state->finished = (rows.size() <= kPageSize);
			if (!state->finished) {
				rows.pop_back();
			}
			moreWrap->toggle(!state->finished, anim::type::instant);
			if (messageId && !state->cursorRevision && !rows.empty()) {
				const auto item = session->data().message(
					FullMsgId(PeerId(peerId), MsgId(messageId)));
				state->newer = item
					? std::optional(item->originalText().text)
					: rows.front().currentText;
			}
			for (const auto &row : rows) {
				auto head = FormatTime(row.event)
					+ U(" · ") + PeerTitle(session, row.from);
				if (!peerId) {
					head += U(" · ") + PeerTitle(session, row.peer);
				}
				if (deleted) {
					head = mark + U(" ") + head;
				}
				auto body = row.text;
				if (!row.media.isEmpty() && row.media != row.text) {
					body = body.isEmpty()
						? row.media
						: (row.media + U("\n") + body);
				}
				if (body.isEmpty()) {
					body = U(Mogram::Lang::Tr("(пусто)"));
				}
				const auto parts = AddCard(weakList);
				const auto card = parts.card;
				const auto key = Key(row.peer, row.id);
				const auto title = card->add(
					object_ptr<Ui::FlatLabel>(
						card,
						head,
						st::defaultSubsectionTitle),
					messageId
						? QMargins(style::ConvertScale(14), style::ConvertScale(10),
							style::ConvertScale(14), 0)
						: QMargins(style::ConvertScale(18), style::ConvertScale(14), style::ConvertScale(56), 0));
				if (messageId) {
					title->setTextColorOverride(st::windowSubTextFg->c);
				}
				if (messageId && state->newer) {
					AddTextDiff(card, row.text, *state->newer);
				} else {
					card->add(
						object_ptr<Ui::FlatLabel>(card, body, st::boxLabel),
						QMargins(style::ConvertScale(18), style::ConvertScale(6), style::ConvertScale(56), style::ConvertScale(14)));
				}
				if (messageId) {
					state->newer = row.text;
				} else if (!deleted) {
					const auto compare = Ui::CreateChild<Ui::RoundButton>(
						card.get(),
						rpl::single(U(Mogram::Lang::Tr("Что изменилось"))),
						st::dialogsPickCancel);
					AddButtonsRow(card, { compare });
					compare->setClickedCallback([=] {
						ShowRevisionsBox(controller, row.peer, row.id);
					});
				}
				if (deleted) {
					const auto original = FullMsgId(PeerId(row.peer), MsgId(row.id));
					if (!query.isEmpty() && FindGhost(session, original)) {
						const auto jump = Ui::CreateChild<Ui::RoundButton>(
							card.get(),
							rpl::single(U(Mogram::Lang::Tr("Перейти к сообщению"))),
							st::dialogsPickCancel);
						AddButtonsRow(card, { jump });
						jump->setClickedCallback([=] {
							if (const auto item = FindGhost(session, original)) {
								box->closeBox();
								controller->showMessage(item);
							}
						});
					}
					selection->removers[key] = parts.collapse;
					AddCheck(card, false, [=](bool on) {
						selection->set(key, on);
					}, [=](Fn<void(bool)> setter) {
						selection->setters[key] = std::move(setter);
					});
				}
			}
			if (!rows.empty()) {
				state->cursorEvent = rows.back().event;
				state->cursorId = rows.back().id;
				state->cursorPeer = rows.back().peer;
				state->cursorRevision = rows.back().revision;
			}
			weakEmpty->setText(list->count()
				? QString()
				: (deleted
					? U(Mogram::Lang::Tr(query.isEmpty()
						? "Здесь пока нет удалённых сообщений."
						: "Ничего не найдено"))
					: U(Mogram::Lang::Tr("Здесь пока нет сохранённых правок."))));
			emptyWrap->toggle(!list->count(), anim::type::instant);
		});
	};
	more->setClickedCallback(loadMore);
	loadMore();
	if (search) {
		const auto timer = new QTimer(search);
		timer->setSingleShot(true);
		QObject::connect(timer, &QTimer::timeout, search, loadMore);
		search->changes() | rpl::on_next([=] {
			const auto generation = state->generation + 1;
			*state = PageState();
			state->generation = generation;
			moreWrap->toggle(false, anim::type::instant);
			selection->picked.clear();
			selection->setters.clear();
			selection->removers.clear();
			selection->changed.fire({});
			list->clear();
			empty->setText(U(Mogram::Lang::Tr("Загрузка...")));
			emptyWrap->toggle(true, anim::type::instant);
			timer->start(250);
		}, search->lifetime());
	}
	if (messageId) {
		return;
	}
	const auto switchKind = Ui::CreateChild<Ui::RoundButton>(
		content.get(),
		rpl::single(deleted ? U(Mogram::Lang::Tr("Правки")) : U(Mogram::Lang::Tr("Удалённые"))),
		st::dialogsPickCancel);
	switchKind->setClickedCallback([=] {
		box->closeBox();
		ShowHistoryBox(
			controller,
			peerId,
			deleted ? Kind::Edited : Kind::Deleted);
	});
	AddButtonsRow(content, { switchKind });
	Ui::AddSkip(content, 10);
}

void ChatsBox(
		not_null<Ui::GenericBox*> box,
		not_null<Window::SessionController*> controller) {
	const auto session = &controller->session();
	const auto store = &StoreFor(session);
	Plugins::RoundedWindow(box);
	const auto content = box->verticalLayout();
	AddHeader(box, content, U(Mogram::Lang::Tr("История по чатам")));
	const auto selection = std::make_shared<Selection>();
	const auto allDeleted = Ui::CreateChild<Ui::RoundButton>(
		content.get(),
		rpl::single(U(Mogram::Lang::Tr("Все удалённые"))),
		st::dialogsPickButton);
	const auto removePicked = Ui::CreateChild<Ui::RoundButton>(
		content.get(),
		rpl::single(U(Mogram::Lang::Tr("Очистить (0)"))),
		st::dialogsPickDanger);
	AddButtonsRow(content, { allDeleted, removePicked });
	allDeleted->setClickedCallback([=] {
		ShowHistoryBox(controller, 0, Kind::Deleted);
	});
	selection->changed.events(
	) | rpl::on_next([=] {
		removePicked->setText(rpl::single(
			U(Mogram::Lang::Tr("Очистить (%1)")).arg(selection->picked.size())));
	}, box->lifetime());
	const auto list = content->add(
		object_ptr<Ui::VerticalLayout>(content),
		QMargins(),
		style::al_justify);
	const auto weakList = QPointer<Ui::VerticalLayout>(list);
	removePicked->setClickedCallback([=] {
		if (selection->picked.empty()) {
			return;
		}
		const auto count = selection->picked.size();
		ConfirmAndRun(
			controller,
			U(Mogram::Lang::Tr("Очистить историю выбранных чатов (%1)?")).arg(count),
			U(Mogram::Lang::Tr("Очистить")),
			[=] {
				for (const auto &key : selection->picked) {
					store->clearPeer(key.first);
					selection->remove(key);
				}
				selection->picked.clear();
				selection->changed.fire({});
			});
	});
	auto rows = std::vector<std::pair<uint64, Counts>>();
	for (const auto &[peer, counts] : store->allCounts()) {
		rows.emplace_back(peer, counts);
	}
	std::sort(rows.begin(), rows.end(), [](const auto &a, const auto &b) {
		return (a.second.deleted + a.second.edited)
			> (b.second.deleted + b.second.edited);
	});
	if (rows.empty()) {
		weakList->add(
			object_ptr<Ui::FlatLabel>(
				weakList,
				U(Mogram::Lang::Tr("История пока пуста.")),
				st::boxLabel),
			QMargins(style::ConvertScale(24), style::ConvertScale(12), style::ConvertScale(24), style::ConvertScale(12)));
	}
	for (const auto &[peer, counts] : rows) {
		const auto parts = AddCard(weakList);
		const auto card = parts.card;
		const auto key = Key(peer, 0);
		const auto kind = counts.deleted ? Kind::Deleted : Kind::Edited;
		const auto id = peer;
		const auto title = card->add(
			object_ptr<Ui::FlatLabel>(
				card,
				PeerTitle(session, peer),
				st::defaultSubsectionTitle),
			QMargins(style::ConvertScale(18), style::ConvertScale(14), style::ConvertScale(56), 0));
		const auto sub = card->add(
			object_ptr<Ui::FlatLabel>(
				card,
				U(Mogram::Lang::Tr("удалено %1 · правок %2")).arg(counts.deleted).arg(
					counts.edited),
				st::boxLabel),
			QMargins(style::ConvertScale(18), style::ConvertScale(4), style::ConvertScale(56), style::ConvertScale(14)));
		title->setAttribute(Qt::WA_TransparentForMouseEvents);
		sub->setAttribute(Qt::WA_TransparentForMouseEvents);
		const auto hit = Ui::CreateChild<Ui::AbstractButton>(card);
		hit->setPointerCursor(true);
		hit->setClickedCallback([=] {
			ShowHistoryBox(controller, id, kind);
		});
		card->sizeValue(
		) | rpl::on_next([=](QSize size) {
			hit->setGeometry(0, 0, size.width(), size.height());
		}, hit->lifetime());
		selection->removers[key] = parts.collapse;
		AddCheck(card, false, [=](bool on) {
			selection->set(key, on);
		}, [=](Fn<void(bool)> setter) {
			selection->setters[key] = std::move(setter);
		});
	}
	Ui::AddSkip(content, 10);
}

void FiltersBox(
		not_null<Ui::GenericBox*> box,
		not_null<Window::SessionController*> controller,
		uint64 peerId) {
	box->setTitle(rpl::single(U(Mogram::Lang::Tr("Фильтры сообщений"))));
	box->setWidth(st::boxWideWidth);
	const auto content = box->verticalLayout();
	Ui::AddSkip(content);
	const auto list = content->add(
		object_ptr<Ui::VerticalLayout>(content),
		QMargins(),
		style::al_justify);
	const auto weakList = QPointer<Ui::VerticalLayout>(list);

	const auto rebuild = [=] {
		if (!weakList) {
			return;
		}
		weakList->clear();
		const auto filters = Filters();
		if (filters.empty()) {
			weakList->add(
				object_ptr<Ui::FlatLabel>(
					weakList,
					U(Mogram::Lang::Tr("Фильтров пока нет.")),
					st::boxLabel),
				st::boxPadding);
		}
		for (const auto &filter : filters) {
			auto text = filter.pattern;
			text += filter.peers.empty()
				? U(Mogram::Lang::Tr("  (везде)"))
				: U(Mogram::Lang::Tr("  (чатов: %1)")).arg(filter.peers.size());
			weakList->add(
				object_ptr<Ui::FlatLabel>(weakList, text, st::boxLabel),
				st::boxPadding);
			const auto remove = weakList->add(
				object_ptr<Ui::LinkButton>(weakList, U(Mogram::Lang::Tr("Удалить"))),
				st::boxPadding);
			const auto id = filter.id;
			remove->setClickedCallback([=] {
				auto now = Filters();
				now.erase(
					std::remove_if(now.begin(), now.end(), [&](const Filter &f) {
						return f.id == id;
					}),
					now.end());
				ReplaceFilters(std::move(now));
			});
		}
	};
	rebuild();
	FiltersChanged() | rpl::on_next(rebuild, box->lifetime());

	Ui::AddDivider(content);
	Ui::AddSkip(content);
	const auto pattern = content->add(
		object_ptr<Ui::InputField>(
			content,
			st::defaultInputField,
			rpl::single(U(Mogram::Lang::Tr("Регулярное выражение")))),
		st::boxPadding);
	const auto ignoreCase = content->add(
		object_ptr<Ui::Checkbox>(content, U(Mogram::Lang::Tr("Без учёта регистра")), true),
		st::boxPadding);
	const auto sample = content->add(
		object_ptr<Ui::InputField>(
			content,
			st::defaultInputField,
			rpl::single(U(Mogram::Lang::Tr("Проверка: введи тестовую строку")))),
		st::boxPadding);
	const auto status = content->add(
		object_ptr<Ui::FlatLabel>(content, QString(), st::boxLabel),
		st::boxPadding);

	const auto refresh = [=] {
		const auto text = pattern->getLastText();
		if (text.isEmpty()) {
			status->setText(QString());
			return;
		}
		const auto error = ValidateFilter(text, ignoreCase->checked());
		if (!error.isEmpty()) {
			status->setText(U(Mogram::Lang::Tr("Ошибка: ")) + error);
		} else if (sample->getLastText().isEmpty()) {
			status->setText(U(Mogram::Lang::Tr("Выражение корректно.")));
		} else {
			status->setText(TestFilter(
				text,
				ignoreCase->checked(),
				sample->getLastText())
				? U(Mogram::Lang::Tr("Совпадает, сообщение будет скрыто."))
				: U(Mogram::Lang::Tr("Не совпадает.")));
		}
	};
	pattern->changes() | rpl::on_next(refresh, pattern->lifetime());
	sample->changes() | rpl::on_next(refresh, sample->lifetime());
	ignoreCase->checkedChanges() | rpl::on_next(refresh, ignoreCase->lifetime());

	box->addButton(rpl::single(U(Mogram::Lang::Tr("Добавить"))), [=] {
		const auto text = pattern->getLastText();
		if (!ValidateFilter(text, ignoreCase->checked()).isEmpty()) {
			refresh();
			pattern->showError();
			return;
		}
		auto now = Filters();
		auto filter = Filter();
		filter.pattern = text;
		filter.ignoreCase = ignoreCase->checked();
		if (peerId) {
			filter.peers.emplace(peerId);
		}
		now.push_back(std::move(filter));
		ReplaceFilters(std::move(now));
		pattern->setText(QString());
		sample->setText(QString());
	});
	box->addButton(rpl::single(U(Mogram::Lang::Tr("Закрыть"))), [=] { box->closeBox(); });
	if (peerId) {
		const auto shown = [=] { return ShowHiddenInChat(peerId); };
		box->addLeftButton(
			rpl::single(U(Mogram::Lang::Tr("Показать скрытое"))),
			[=] {
				SetShowHiddenInChat(peerId, !shown());
			});
	}
}

} // namespace

void ShowHistoryBox(
		not_null<Window::SessionController*> controller,
		uint64 peerId,
		Kind kind) {
	controller->show(Box(
		HistoryBox,
		controller,
		peerId,
		kind,
		int64(0),
		HistoryFilter()));
}

void ShowRevisionsBox(
		not_null<Window::SessionController*> controller,
		uint64 peerId,
		int64 messageId) {
	controller->show(Box(
		HistoryBox,
		controller,
		peerId,
		Kind::Edited,
		messageId,
		HistoryFilter()));
}

void ShowChatsBox(not_null<Window::SessionController*> controller) {
	controller->show(Box(ChatsBox, controller));
}

void ShowFiltersBox(
		not_null<Window::SessionController*> controller,
		uint64 peerId) {
	controller->show(Box(FiltersBox, controller, peerId));
}

void FillGhostMenu(
		not_null<Ui::PopupMenu*> menu,
		not_null<Window::SessionController*> controller,
		std::vector<not_null<HistoryItem*>> items,
		Fn<void(FullMsgId)> reply) {
	if (items.empty()) {
		return;
	}
	std::stable_sort(items.begin(), items.end(), [](
			not_null<HistoryItem*> a,
			not_null<HistoryItem*> b) {
		return a->date() < b->date();
	});
	struct Entry {
		QString name;
		QString link;
		QString text;
		FullMsgId id;
	};
	auto entries = std::vector<Entry>();
	for (const auto &item : items) {
		const auto from = item->from();
		const auto username = from->username();
		entries.push_back({
			.name = from->name(),
			.link = username.isEmpty()
				? (u"tg://user?id="_q + QString::number(from->id.value))
				: (u"https://t.me/"_q + username),
			.text = item->originalText().text,
			.id = item->fullId(),
		});
	}
	const auto session = &items.front()->history()->session();
	const auto count = int(entries.size());
	const auto suffix = (count > 1)
		? (u" ("_q + QString::number(count) + ')')
		: QString();
	if (count == 1 && reply) {
		const auto id = entries.front().id;
		menu->addAction(
			QString::fromUtf8(Mogram::Lang::Tr("Ответить")),
			[=] { reply(id); },
			&st::menuIconReply);
	}
	menu->addAction(QString::fromUtf8(Mogram::Lang::Tr("Переслать")) + suffix, [=] {
		Window::ShowChooseRecipientBox(controller, [=](
				not_null<Data::Thread*> thread) {
			// По одному сообщению на каждое удалённое.
			for (const auto &entry : entries) {
				auto message = Api::MessageToSend(Api::SendAction(thread));
				const auto head = QString::fromUtf8(Mogram::Lang::Tr("Переслано от "));
				message.textWithTags.text = head
					+ entry.name
					+ '\n'
					+ entry.text;
				message.textWithTags.tags.push_back({
					int(head.size()),
					int(entry.name.size()),
					entry.link });
				message.webPage.removed = true;
				thread->session().api().sendMessage(std::move(message));
			}
			return true;
		});
	}, &st::menuIconForward);
	menu->addAction(QString::fromUtf8(Mogram::Lang::Tr("Копировать текст")) + suffix, [=] {
		auto all = QStringList();
		for (const auto &entry : entries) {
			all.push_back((count > 1)
				? (entry.name + u": "_q + entry.text)
				: entry.text);
		}
		QGuiApplication::clipboard()->setText(all.join('\n'));
	}, &st::menuIconCopy);
	menu->addAction(QString::fromUtf8(Mogram::Lang::Tr("Убрать из истории")) + suffix, [=] {
		for (const auto &entry : entries) {
			if (const auto strong = session->data().message(entry.id)) {
				RemoveGhost(strong);
			}
		}
	}, &st::menuIconDelete);
}


namespace {

constexpr auto kDeletePage = 100;

struct DeleteMineState {
	base::weak_ptr<Main::Session> session;
	PeerId peerId = 0;
	std::vector<MTPint> ids;
	int found = 0;
	int deleted = 0;
	bool cancelled = false;
	bool deleting = false;
	mtpRequestId request = 0;
	QPointer<Ui::GenericBox> box;
	QPointer<Ui::FlatLabel> label;
	base::weak_ptr<Window::SessionController> controller;
	// Для обхода нескольких чатов: вместо закрытия окна идём к следующему.
	Fn<void()> onFinish;
};

void RunDeleteMine(std::shared_ptr<DeleteMineState> state) {
	const auto session = state->session.get();
	const auto peer = session ? session->data().peerLoaded(state->peerId) : nullptr;
	if (!peer) {
		return;
	}
	const auto setLabel = [=](const QString &text) {
		if (state->label) {
			state->label->setText(text);
		}
	};
	const auto finish = [=] {
		state->request = 0;
		if (state->onFinish) {
			const auto next = state->onFinish;
			next();
			return;
		}
		if (const auto box = state->box) {
			box->closeBox();
		}
		if (const auto controller = state->controller.get()) {
			controller->showToast(state->cancelled
				? QString::fromUtf8(Mogram::Lang::Tr("Остановлено. Удалено сообщений: %1")).arg(state->deleted)
				: QString::fromUtf8(Mogram::Lang::Tr("Готово. Удалено сообщений: %1")).arg(state->deleted));
		}
	};
	// Фаза 2: удаляем найденные id пачками.
	const auto deleteNext = std::make_shared<Fn<void()>>();
	*deleteNext = [=] {
		if (state->cancelled || state->ids.empty()) {
			finish();
			return;
		}
		const auto count = std::min<int>(state->ids.size(), kDeletePage);
		auto batch = QVector<MTPint>();
		for (auto i = 0; i != count; ++i) {
			batch.push_back(state->ids[state->ids.size() - 1 - i]);
		}
		state->ids.resize(state->ids.size() - count);
		const auto done = [=](const MTPmessages_AffectedMessages &result) {
			session->api().applyAffectedMessages(peer, result);
			state->deleted += count;
			setLabel(QString::fromUtf8(Mogram::Lang::Tr("Удалено %1 из %2")).arg(state->deleted).arg(state->found));
			(*deleteNext)();
		};
		const auto fail = [=](const MTP::Error &) {
			finish();
		};
		if (const auto channel = peer->asChannel()) {
			state->request = session->api().request(MTPchannels_DeleteMessages(
				channel->inputChannel(),
				MTP_vector<MTPint>(batch)
			)).done(done).fail(fail).send();
		} else {
			state->request = session->api().request(MTPmessages_DeleteMessages(
				MTP_flags(MTPmessages_DeleteMessages::Flag::f_revoke),
				MTP_vector<MTPint>(batch)
			)).done(done).fail(fail).send();
		}
	};
	// Фаза 1: собираем id своих сообщений постранично.
	const auto isUserChat = peer->isUser();
	const auto searchNext = std::make_shared<Fn<void(int)>>();
	*searchNext = [=](int offsetId) {
		if (state->cancelled) {
			finish();
			return;
		}
		const auto received = [=](const MTPmessages_Messages &result) {
			auto messages = QVector<MTPMessage>();
			result.match([&](const MTPDmessages_messagesNotModified &) {
			}, [&](const auto &data) {
				messages = data.vmessages().v;
			});
			auto lowest = 0;
			for (const auto &message : messages) {
				message.match([&](const MTPDmessage &data) {
					const auto id = data.vid().v;
					lowest = lowest ? std::min(lowest, id) : id;
					// В личке сносим всю переписку, включая сообщения собеседника:
					// это осознанное «выжженная земля» у кнопки удаления.
					if (data.is_out() || !isUserChat) {
						state->ids.push_back(MTP_int(id));
						++state->found;
					}
				}, [&](const auto &) {
				});
			}
			setLabel(QString::fromUtf8(Mogram::Lang::Tr("Найдено своих сообщений: %1")).arg(state->found));
			if (messages.isEmpty() || !lowest) {
				if (qEnvironmentVariableIsSet("MOGRAM_DELETE_DRYRUN")) {
					state->ids.clear();
					state->deleted = state->found;
					state->cancelled = true;
					finish();
					return;
				}
				state->deleting = true;
				setLabel(QString::fromUtf8(Mogram::Lang::Tr("Найдено: %1. Удаляю…")).arg(state->found));
				(*deleteNext)();
			} else {
				(*searchNext)(lowest);
			}
		};
		const auto fail = [=](const MTP::Error &) {
			// Что нашли, то удаляем.
			state->deleting = true;
			(*deleteNext)();
		};
		if (isUserChat) {
			state->request = session->api().request(MTPmessages_GetHistory(
				peer->input(),
				MTP_int(offsetId),
				MTP_int(0),
				MTP_int(0),
				MTP_int(kDeletePage),
				MTP_int(0),
				MTP_int(0),
				MTP_long(0)
			)).done(received).fail(fail).send();
		} else {
			state->request = session->api().request(MTPmessages_Search(
				MTP_flags(MTPmessages_Search::Flag::f_from_id),
				peer->input(),
				MTP_string(),
				session->user()->input(),
				MTP_inputPeerEmpty(),
				MTP_vector<MTPReaction>(),
				MTP_int(0),
				MTP_inputMessagesFilterEmpty(),
				MTP_int(0),
				MTP_int(0),
				MTP_int(offsetId),
				MTP_int(0),
				MTP_int(kDeletePage),
				MTP_int(0),
				MTP_int(0),
				MTP_long(0)
			)).done(received).fail(fail).send();
		}
	};
	(*searchNext)(0);
}

} // namespace

bool CanDeleteMyMessages(not_null<PeerData*> peer) {
	if (const auto channel = peer->asChannel()) {
		return channel->isMegagroup();
	}
	return peer->isUser() || peer->isChat();
}

void ShowDeleteMyMessages(
		not_null<Window::SessionController*> controller,
		not_null<PeerData*> peer) {
	const auto title = peer->isSelf()
		? QString::fromUtf8(Mogram::Lang::Tr("Избранное"))
		: peer->name();
	const auto weak = base::make_weak(controller);
	const auto session = base::make_weak(&peer->session());
	const auto peerId = peer->id;
	controller->show(Ui::MakeConfirmBox({
		.text = rpl::single(QString::fromUtf8(
			Mogram::Lang::Tr("Удалить все ваши сообщения в «%1»?\n\nОни исчезнут у всех участников чата. Отменить это нельзя.")).arg(title)),
		.confirmed = [=](Fn<void()> &&close) {
			close();
			const auto strong = weak.get();
			if (!strong) {
				return;
			}
			const auto state = std::make_shared<DeleteMineState>();
			state->session = session;
			state->peerId = peerId;
			state->controller = weak;
			strong->show(Box([=](not_null<Ui::GenericBox*> box) {
				state->box = box;
				box->setTitle(rpl::single(QString::fromUtf8(Mogram::Lang::Tr("Удаление моих сообщений"))));
				const auto content = box->verticalLayout();
				Ui::AddSkip(content);
				state->label = content->add(
					object_ptr<Ui::FlatLabel>(
						content,
						QString::fromUtf8(Mogram::Lang::Tr("Ищу ваши сообщения…")),
						st::boxLabel),
					st::boxPadding);
				Ui::AddSkip(content);
				box->addButton(
					rpl::single(QString::fromUtf8(Mogram::Lang::Tr("Остановить"))),
					[=] {
						state->cancelled = true;
						if (const auto strong = state->session.get()) {
							if (state->request) {
								strong->api().request(state->request).cancel();
							}
						}
						box->closeBox();
					},
					st::attentionBoxButton);
				box->boxClosing() | rpl::on_next([=] {
					if (!state->cancelled) {
						LOG(("Mogram: delete-mine: окно закрыто, найдено %1, удалено %2.").arg(state->found).arg(state->deleted));
					}
					state->cancelled = true;
				}, box->lifetime());
			}));
			// Окно подтверждения ещё закрывается: даём ему закрыться, иначе
			// новое окно уходит вместе с ним и поиск отменяется сам.
			QTimer::singleShot(400, [=] {
				RunDeleteMine(state);
			});
		},
		.confirmText = rpl::single(QString::fromUtf8(Mogram::Lang::Tr("Удалить"))),
		.confirmStyle = &st::attentionBoxButton,
		.title = rpl::single(QString::fromUtf8(Mogram::Lang::Tr("Удалить все мои сообщения"))),
	}));
}

namespace {

struct DeleteMultiState {
	base::weak_ptr<Main::Session> session;
	base::weak_ptr<Window::SessionController> controller;
	std::vector<PeerId> peers;
	int index = 0;
	int deleted = 0;
	bool cancelled = false;
	QPointer<Ui::GenericBox> box;
	QPointer<Ui::FlatLabel> label;
	std::shared_ptr<DeleteMineState> current;
};

void RunDeleteMulti(std::shared_ptr<DeleteMultiState> multi) {
	const auto session = multi->session.get();
	const auto finishAll = [=] {
		if (const auto box = multi->box) {
			box->closeBox();
		}
		if (const auto controller = multi->controller.get()) {
			controller->showToast(multi->cancelled
				? QString::fromUtf8(Mogram::Lang::Tr("Остановлено. Удалено сообщений: %1")).arg(multi->deleted)
				: QString::fromUtf8(Mogram::Lang::Tr("Готово. Удалено сообщений: %1")).arg(multi->deleted));
		}
	};
	if (!session || multi->cancelled || multi->index >= int(multi->peers.size())) {
		finishAll();
		return;
	}
	const auto peerId = multi->peers[multi->index];
	const auto peer = session->data().peerLoaded(peerId);
	const auto title = !peer
		? QString()
		: peer->isSelf()
		? QString::fromUtf8(Mogram::Lang::Tr("Избранное"))
		: peer->name();
	if (multi->label) {
		multi->label->setText(QString::fromUtf8(Mogram::Lang::Tr("Чат %1 из %2: %3"))
			.arg(multi->index + 1)
			.arg(multi->peers.size())
			.arg(title));
	}
	const auto state = std::make_shared<DeleteMineState>();
	multi->current = state;
	state->session = multi->session;
	state->peerId = peerId;
	state->controller = multi->controller;
	state->label = multi->label;
	state->onFinish = [=] {
		multi->deleted += state->deleted;
		++multi->index;
		RunDeleteMulti(multi);
	};
	RunDeleteMine(state);
}

} // namespace

void ShowDeleteMyMessagesForPeers(
		not_null<Window::SessionController*> controller,
		const std::vector<PeerId> &peers) {
	auto allowed = std::vector<PeerId>();
	for (const auto id : peers) {
		if (const auto peer = controller->session().data().peerLoaded(id)) {
			if (CanDeleteMyMessages(peer)) {
				allowed.push_back(id);
			}
		}
	}
	if (allowed.empty()) {
		controller->showToast(U(Mogram::Lang::Tr("В выбранных чатах нечего удалять.")));
		return;
	}
	const auto weak = base::make_weak(controller);
	ConfirmAndRun(
		controller,
		U(Mogram::Lang::Tr("Удалить все ваши сообщения в выбранных чатах (%1)?\n\nОни исчезнут у всех участников. Отменить это нельзя."))
			.arg(allowed.size()),
		U(Mogram::Lang::Tr("Удалить")),
		[=] {
			const auto strong = weak.get();
			if (!strong) {
				return;
			}
			const auto multi = std::make_shared<DeleteMultiState>();
			multi->session = base::make_weak(&strong->session());
			multi->controller = weak;
			multi->peers = allowed;
			strong->show(Box([=](not_null<Ui::GenericBox*> progress) {
				multi->box = progress;
				progress->setTitle(rpl::single(U(Mogram::Lang::Tr("Удаление моих сообщений"))));
				const auto inner = progress->verticalLayout();
				Ui::AddSkip(inner);
				multi->label = inner->add(
					object_ptr<Ui::FlatLabel>(
						inner,
						U(Mogram::Lang::Tr("Ищу ваши сообщения…")),
						st::boxLabel),
					st::boxPadding);
				Ui::AddSkip(inner);
				progress->addButton(
					rpl::single(U(Mogram::Lang::Tr("Остановить"))),
					[=] {
						multi->cancelled = true;
						if (const auto current = multi->current) {
							current->cancelled = true;
							if (const auto s = current->session.get()) {
								if (current->request) {
									s->api().request(current->request).cancel();
								}
							}
						}
						progress->closeBox();
					},
					st::attentionBoxButton);
				progress->boxClosing() | rpl::on_next([=] {
					multi->cancelled = true;
				}, progress->lifetime());
			}));
			RunDeleteMulti(multi);
		});
}

} // namespace Mogram::History
