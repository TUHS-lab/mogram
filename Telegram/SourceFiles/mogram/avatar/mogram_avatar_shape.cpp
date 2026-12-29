// This file is part of Mogram, https://github.com/TUHS-lab/mogram
// (c) 2026 @tuhss (https://t.me/tuhss). GPLv3 with the attribution term
// of MOGRAM_NOTICE.md (section 7(b)): keep this notice when copying.
// mogram-id: b4e8cd12
#include "mogram/avatar/mogram_avatar_shape.h"
#include "mogram/lang/mogram_lang.h"

#include "base/event_filter.h"
#include "core/application.h"
#include "data/data_channel.h"
#include "data/data_peer.h"
#include "data/data_user.h"
#include "mogram/settings/mogram_settings.h"
#include "mogram/ui/mogram_box_parts.h"
#include "mainwindow.h"
#include "media/audio/media_audio_track.h"
#include "ui/unread_badge.h"

#include <QtCore/QRandomGenerator>
#include <QtCore/QTimer>
#include "styles/style_layers.h"
#include "ui/layers/generic_box.h"
#include "ui/widgets/labels.h"
#include "window/window_session_controller.h"

#include <QtWidgets/QApplication>

#include "ui/painter.h"
#include "ui/rect.h"
#include "ui/userpic_view.h"
#include "ui/vertical_list.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/scroll_area.h"
#include "ui/wrap/vertical_layout.h"
#include "window/window_controller.h"

#include "styles/style_menu_icons.h"
#include "styles/style_widgets.h"

#include <QtGui/QAccessible>
#include <QtGui/QBrush>
#include <QtGui/QKeyEvent>
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>
#include <QtGui/QRegion>
#include <QtGui/QTransform>

#include <array>
#include <cmath>

namespace Mogram::Badges {
[[nodiscard]] Ui::BotVerifyDetails Synthetic(not_null<UserData*> user);
} // namespace Mogram::Badges

namespace Mogram::Avatar {
namespace {

namespace S = Mogram::Settings;

constexpr auto kCategoryNames = std::array{
	"Люди",
	"Боты",
	"Группы",
	"Каналы",
	"Форумы",
};
constexpr auto kForumCategory = 4;
int CurrentShape = 0;

enum class Toilets { Original, Verified, Off };

auto ToiletMode = Toilets::Original;
uint64 ToiletRevision = 0;

[[nodiscard]] const QImage &ToiletImage() {
	static const auto image = QImage(u":/gui/art/moka_avatar_toilet.png"_q);
	return image;
}

void PlayFlush(not_null<Window::SessionController*> controller) {
	const auto body = controller->widget()->bodyWidget();
	const auto stage = Ui::CreateChild<Ui::RpWidget>(body);
	stage->setAttribute(Qt::WA_TransparentForMouseEvents);
	stage->setGeometry(body->rect());
	stage->show();
	stage->raise();
	body->sizeValue() | rpl::on_next([=](QSize size) {
		stage->setGeometry(QRect(QPoint(), size));
	}, stage->lifetime());

	auto sound = Media::Audio::Current().createTrack();
	sound->fillFromFile(u":/gui/art/moka_toilet_flush.wav"_q);
	if (!sound->failed()) {
		sound->playOnce(0.8);
		stage->lifetime().make_state<std::unique_ptr<Media::Audio::Track>>(
			std::move(sound));
	}

	struct Drop {
		double x;
		double width;
		double delay;
		double duration;
		double tilt;
	};
	auto drops = std::array<Drop, 96>();
	auto &random = *QRandomGenerator::global();
	for (auto &drop : drops) {
		drop = {
			.x = random.generateDouble(),
			.width = 0.035 + random.generateDouble() * 0.065,
			.delay = random.generateDouble() * 1.4,
			.duration = 0.8 + random.generateDouble() * 0.7,
			.tilt = -45. + random.generateDouble() * 90.,
		};
	}
	const auto started = crl::now();
	stage->paintOn([=](QPainter &p) {
		static const auto image = QImage(u":/gui/art/moka_skibidi_rain.png"_q);
		if (image.isNull()) {
			return;
		}
		const auto elapsed = (crl::now() - started) / 1000.;
		p.setRenderHint(QPainter::SmoothPixmapTransform);
		for (const auto &drop : drops) {
			const auto progress = (elapsed - drop.delay) / drop.duration;
			if (progress < 0. || progress > 1.) {
				continue;
			}
			const auto width = stage->width() * drop.width;
			const auto height = image.height() * width / image.width();
			const auto y = -height + (stage->height() + 2. * height)
				* progress * (0.65 + 0.35 * progress);
			p.save();
			p.translate(stage->width() * drop.x, y);
			p.rotate(drop.tilt * (progress - 0.5));
			p.drawImage(QRectF(-width / 2., -height / 2., width, height), image);
			p.restore();
		}
	});
	const auto timer = new QTimer(stage);
	timer->setTimerType(Qt::PreciseTimer);
	QObject::connect(timer, &QTimer::timeout, stage, [=] {
		if (crl::now() - started >= 3000) {
			stage->deleteLater();
		} else {
			stage->update();
		}
	});
	timer->start(16);
}

void SetToilets(Toilets mode) {
	ToiletMode = mode;
	++ToiletRevision;
	for (const auto widget : QApplication::allWidgets()) {
		if (widget->isVisible()) {
			widget->update();
		}
	}
}

[[nodiscard]] QString U(const char *text) {
	return QString::fromUtf8(text);
}

[[nodiscard]] const std::vector<const char*> &Names() {
	static const auto result = std::vector<const char*>{
		Mogram::Lang::Tr("Как в Telegram"),
		Mogram::Lang::Tr("Круг"),
		Mogram::Lang::Tr("Скруглённый квадрат"),
		Mogram::Lang::Tr("Суперэллипс"),
		Mogram::Lang::Tr("Квадрат"),
		Mogram::Lang::Tr("Шестиугольник"),
		Mogram::Lang::Tr("Восьмиугольник"),
		Mogram::Lang::Tr("Ромб"),
		Mogram::Lang::Tr("Щит"),
		Mogram::Lang::Tr("Сердце"),
		Mogram::Lang::Tr("Звезда"),
		Mogram::Lang::Tr("Волнистый круг"),
		Mogram::Lang::Tr("Цветок"),
		Mogram::Lang::Tr("Капля"),
		Mogram::Lang::Tr("Треугольник"),
		Mogram::Lang::Tr("Пятиугольник"),
		Mogram::Lang::Tr("Овал вертикальный"),
		Mogram::Lang::Tr("Овал горизонтальный"),
		Mogram::Lang::Tr("Лист"),
		Mogram::Lang::Tr("Скошенный квадрат"),
		Mogram::Lang::Tr("Лепесток"),
	};
	return result;
}

// Многоугольник со скруглёнными углами в единичном квадрате.
[[nodiscard]] QPainterPath RoundedPoly(
		const std::vector<QPointF> &points,
		double radius) {
	auto path = QPainterPath();
	const auto count = int(points.size());
	for (auto i = 0; i != count; ++i) {
		const auto prev = points[(i + count - 1) % count];
		const auto cur = points[i];
		const auto next = points[(i + 1) % count];
		const auto toPrev = prev - cur;
		const auto toNext = next - cur;
		const auto lenPrev = std::hypot(toPrev.x(), toPrev.y());
		const auto lenNext = std::hypot(toNext.x(), toNext.y());
		const auto r = std::min({ radius, lenPrev / 2., lenNext / 2. });
		const auto start = cur + toPrev * (r / lenPrev);
		const auto end = cur + toNext * (r / lenNext);
		if (i == 0) {
			path.moveTo(start);
		} else {
			path.lineTo(start);
		}
		path.quadTo(cur, end);
	}
	path.closeSubpath();
	return path;
}

[[nodiscard]] std::vector<QPointF> RegularPolygon(
		int sides,
		double radius,
		double startAngle) {
	auto result = std::vector<QPointF>();
	for (auto i = 0; i != sides; ++i) {
		const auto a = startAngle + i * 2 * M_PI / sides;
		result.emplace_back(0.5 + radius * std::cos(a), 0.5 + radius * std::sin(a));
	}
	return result;
}

// Кривая r(θ) вокруг центра квадрата.
template <typename Radius>
[[nodiscard]] QPainterPath Polar(Radius &&radius) {
	auto path = QPainterPath();
	constexpr auto kSteps = 240;
	for (auto i = 0; i != kSteps; ++i) {
		const auto a = i * 2 * M_PI / kSteps;
		const auto r = radius(a);
		const auto point = QPointF(0.5 + r * std::cos(a), 0.5 + r * std::sin(a));
		if (i == 0) {
			path.moveTo(point);
		} else {
			path.lineTo(point);
		}
	}
	path.closeSubpath();
	return path;
}

[[nodiscard]] QPainterPath BuildUnitPath(int shape) {
	auto path = QPainterPath();
	switch (shape) {
	case 1:
		path.addEllipse(QRectF(0, 0, 1, 1));
		break;
	case 2:
		path.addRoundedRect(QRectF(0, 0, 1, 1), 0.3, 0.3);
		break;
	case 3:
		path = Polar([](double a) {
			const auto c = std::abs(std::cos(a));
			const auto s = std::abs(std::sin(a));
			return 0.5 / std::pow(std::pow(c, 4) + std::pow(s, 4), 0.25);
		});
		break;
	case 4:
		path.addRoundedRect(QRectF(0, 0, 1, 1), 0.1, 0.1);
		break;
	case 5:
		path = RoundedPoly(RegularPolygon(6, 0.5, -M_PI / 2), 0.14);
		break;
	case 6:
		path = RoundedPoly(RegularPolygon(8, 0.5, -M_PI / 8), 0.1);
		break;
	case 7:
		path = RoundedPoly({
			{ 0.5, 0.0 }, { 1.0, 0.5 }, { 0.5, 1.0 }, { 0.0, 0.5 },
		}, 0.16);
		break;
	case 8:
		path = RoundedPoly({
			{ 0.08, 0.04 }, { 0.92, 0.04 }, { 0.92, 0.55 },
			{ 0.5, 0.98 }, { 0.08, 0.55 },
		}, 0.14);
		break;
	case 9:
		path.moveTo(0.5, 0.95);
		path.cubicTo(0.15, 0.7, 0.02, 0.5, 0.02, 0.3);
		path.cubicTo(0.02, 0.12, 0.17, 0.03, 0.3, 0.03);
		path.cubicTo(0.4, 0.03, 0.47, 0.09, 0.5, 0.16);
		path.cubicTo(0.53, 0.09, 0.6, 0.03, 0.7, 0.03);
		path.cubicTo(0.83, 0.03, 0.98, 0.12, 0.98, 0.3);
		path.cubicTo(0.98, 0.5, 0.85, 0.7, 0.5, 0.95);
		path.closeSubpath();
		break;
	case 10: {
		auto points = std::vector<QPointF>();
		for (auto i = 0; i != 10; ++i) {
			const auto a = -M_PI / 2 + i * M_PI / 5;
			const auto r = (i % 2) ? 0.23 : 0.5;
			points.emplace_back(0.5 + r * std::cos(a), 0.53 + r * std::sin(a));
		}
		path = RoundedPoly(points, 0.07);
	} break;
	case 11:
		path = Polar([](double a) { return 0.43 + 0.07 * std::cos(10 * a); });
		break;
	case 12:
		path = Polar([](double a) { return 0.37 + 0.13 * std::cos(6 * a); });
		break;
	case 13:
		path.moveTo(0.5, 0.02);
		path.cubicTo(0.65, 0.25, 0.92, 0.38, 0.92, 0.62);
		path.cubicTo(0.92, 0.84, 0.74, 0.98, 0.5, 0.98);
		path.cubicTo(0.26, 0.98, 0.08, 0.84, 0.08, 0.62);
		path.cubicTo(0.08, 0.38, 0.35, 0.25, 0.5, 0.02);
		path.closeSubpath();
		break;
	case 14:
		path = RoundedPoly({
			{ 0.5, 0.06 }, { 0.97, 0.9 }, { 0.03, 0.9 },
		}, 0.2);
		break;
	case 15:
		path = RoundedPoly(RegularPolygon(5, 0.52, -M_PI / 2), 0.14);
		break;
	case 16:
		path.addEllipse(QRectF(0.14, 0, 0.72, 1));
		break;
	case 17:
		path.addEllipse(QRectF(0, 0.14, 1, 0.72));
		break;
	case 18: {
		const auto big = 0.5;
		const auto small = 0.08;
		path.moveTo(big, 0);
		path.lineTo(1 - small, 0);
		path.arcTo(QRectF(1 - 2 * small, 0, 2 * small, 2 * small), 90, -90);
		path.lineTo(1, 1 - big);
		path.arcTo(QRectF(1 - 2 * big, 1 - 2 * big, 2 * big, 2 * big), 0, -90);
		path.lineTo(small, 1);
		path.arcTo(QRectF(0, 1 - 2 * small, 2 * small, 2 * small), 270, -90);
		path.lineTo(0, big);
		path.arcTo(QRectF(0, 0, 2 * big, 2 * big), 180, -90);
		path.closeSubpath();
	} break;
	case 19:
		path = RoundedPoly({
			{ 0.28, 0.0 }, { 0.72, 0.0 }, { 1.0, 0.28 }, { 1.0, 0.72 },
			{ 0.72, 1.0 }, { 0.28, 1.0 }, { 0.0, 0.72 }, { 0.0, 0.28 },
		}, 0.03);
		break;
	case 20: {
		const auto big = 0.5;
		path.moveTo(big, 0);
		path.arcTo(QRectF(1 - 2 * big, 0, 2 * big, 2 * big), 90, -90);
		path.lineTo(1, 1);
		path.lineTo(big, 1);
		path.arcTo(QRectF(0, 1 - 2 * big, 2 * big, 2 * big), 270, -90);
		path.lineTo(0, big);
		path.arcTo(QRectF(0, 0, 2 * big, 2 * big), 180, -90);
		path.closeSubpath();
	} break;
	default:
		path.addEllipse(QRectF(0, 0, 1, 1));
		break;
	}
	return path;
}

[[nodiscard]] const QPainterPath &UnitPath(int shape) {
	static const auto paths = [] {
		auto result = std::array<QPainterPath, 21>();
		for (auto i = 0; i != 21; ++i) {
			result[i] = BuildUnitPath(i);
		}
		return result;
	}();
	if (shape >= 0 && shape < int(paths.size())) {
		return paths[shape];
	}
	return paths[0];
}

[[nodiscard]] QString KeyFor(int type) {
	switch (type) {
	case 0: return u"avatar.shape.user"_q;
	case 1: return u"avatar.shape.bot"_q;
	case 2: return u"avatar.shape.group"_q;
	case 3: return u"avatar.shape.channel"_q;
	default: return u"avatar.shape.forum"_q;
	}
}

[[nodiscard]] QPainterPath PreviewPath(int category, int shape) {
	if (category == kForumCategory && shape == 0) {
		auto path = QPainterPath();
		const auto radius = Ui::ForumUserpicRadiusMultiplier();
		path.addRoundedRect(QRectF(0, 0, 1, 1), radius, radius);
		return path;
	}
	return UnitPath(shape);
}

[[nodiscard]] QImage MaskPhoto(const QImage &photo, const QPainterPath &mask) {
	if (photo.isNull()) {
		return {};
	}
	auto result = QImage(photo.size(), QImage::Format_ARGB32_Premultiplied);
	result.fill(Qt::transparent);
	auto p = QPainter(&result);
	p.setRenderHint(QPainter::Antialiasing);
	p.setRenderHint(QPainter::SmoothPixmapTransform);
	p.setPen(Qt::NoPen);
	p.setBrush(QBrush(photo));
	p.drawPath(QTransform::fromScale(photo.width(), photo.height()).map(mask));
	p.end();
	return result;
}

class SelectionButton final : public Ui::RippleButton {
public:
	SelectionButton(QWidget *parent, bool tab)
	: Ui::RippleButton(parent, st::defaultRippleAnimation) {
		setIsPageTab(tab);
		setIsListItem(!tab);
		setPointerCursor(true);
		setSelected(false);
	}

	void setSelected(bool value) {
		setFocusPolicy(value ? Qt::StrongFocus : Qt::ClickFocus);
		if (_selected != value) {
			_selected = value;
			auto event = QAccessibleEvent(
				this,
				value ? QAccessible::SelectionAdd : QAccessible::SelectionRemove);
			QAccessible::updateAccessibility(&event);
			update();
		}
	}

	Ui::AccessibilityState accessibilityState() const override {
		auto state = Ui::RippleButton::accessibilityState();
		state.selectable = true;
		state.selected = _selected;
		return state;
	}

private:
	bool _selected = false;
};

[[nodiscard]] QPainterPath PillPath(QRectF rect) {
	auto path = QPainterPath();
	path.addRoundedRect(rect, rect.height() / 2., rect.height() / 2.);
	return path;
}

[[nodiscard]] QPainterPath SegmentPath(QRectF rect, qreal left, qreal right) {
	auto path = QPainterPath();
	path.moveTo(rect.left() + left, rect.top());
	path.lineTo(rect.right() - right, rect.top());
	path.arcTo(QRectF(rect.right() - 2 * right, rect.top(), 2 * right, 2 * right), 90, -90);
	path.lineTo(rect.right(), rect.bottom() - right);
	path.arcTo(QRectF(rect.right() - 2 * right, rect.bottom() - 2 * right, 2 * right, 2 * right), 0, -90);
	path.lineTo(rect.left() + left, rect.bottom());
	path.arcTo(QRectF(rect.left(), rect.bottom() - 2 * left, 2 * left, 2 * left), 270, -90);
	path.lineTo(rect.left(), rect.top() + left);
	path.arcTo(QRectF(rect.left(), rect.top(), 2 * left, 2 * left), 180, -90);
	path.closeSubpath();
	return path;
}

void PaintCheck(QPainter &p, const QPointF &center, int stroke) {
	auto path = QPainterPath();
	const auto unit = stroke / 2.;
	path.moveTo(center + QPointF(-5. * unit, 0.));
	path.lineTo(center + QPointF(-1.5 * unit, 3.5 * unit));
	path.lineTo(center + QPointF(5. * unit, -3.5 * unit));
	auto pen = p.pen();
	pen.setWidth(stroke);
	pen.setCapStyle(Qt::RoundCap);
	pen.setJoinStyle(Qt::RoundJoin);
	p.setPen(pen);
	p.setBrush(Qt::NoBrush);
	p.drawPath(path);
}

void AvatarShapesBox(not_null<Ui::GenericBox*> box) {
	const auto s = [](int value) { return style::ConvertScale(value); };
	const auto side = s(14);
	BoxParts::StyleCustomBox(box);
	box->setWidth(s(512));
	box->setMaxHeight(s(610));

	const auto pinned = box->setPinnedToTopContent(
		object_ptr<Ui::VerticalLayout>(box));
	const auto header = pinned->add(
		object_ptr<Ui::RpWidget>(pinned),
		QMargins(s(10), s(10), s(10), s(10)));
	header->resize(header->width(), std::max(s(40), BoxParts::kRoundSize));
	const auto close = BoxParts::MakeRoundButton(
		header,
		BoxParts::RoundIcon::Close,
		[=] { box->closeBox(); });
	close->setAccessibleName(U(Lang::Tr("Закрыть")));
	const auto title = Ui::CreateChild<Ui::FlatLabel>(
		header,
		U(Lang::Tr("Формы аватарок")),
		st::boxTitle);
	header->widthValue() | rpl::on_next([=](int width) {
		close->moveToLeft(0, (header->height() - close->height()) / 2, width);
		title->move((width - title->width()) / 2,
			(header->height() - title->height()) / 2);
	}, header->lifetime());

	struct State {
		int category = 0;
		int shape = 0;
		QImage photo = QImage(u":/gui/art/mogram_avatar_preview.jpg"_q);
		QImage masked;
		rpl::event_stream<> previewChanged;
		std::array<SelectionButton*, kCategoryNames.size()> buttons = {};
		std::vector<SelectionButton*> shapes;
	};
	const auto state = box->lifetime().make_state<State>();
	const auto preview = pinned->add(
		object_ptr<Ui::RpWidget>(pinned),
		QMargins(side, 0, side, s(12)));
	preview->resize(preview->width(), s(144));
	preview->paintOn([=](QPainter &p) {
		BoxParts::PaintCard(p, preview->rect());
		const auto size = QSize(s(112), s(112));
		const auto target = style::centerrect(preview->rect(), QRect(QPoint(), size));
		p.setRenderHint(QPainter::SmoothPixmapTransform);
		p.drawImage(target, state->masked);
	});

	const auto tabs = pinned->add(
		object_ptr<Ui::RpWidget>(pinned),
		QMargins(side, 0, side, s(12)));
	tabs->resize(tabs->width(), s(36));
	const auto list = box->verticalLayout();
	const auto frame = list->add(
		object_ptr<Ui::RpWidget>(list),
		QMargins(side, s(4), side, s(16)));
	const auto rowHeight = s(40);
	const auto rowInset = s(2);
	const auto listInset = s(4);
	frame->resize(frame->width(), (rowHeight + 2 * rowInset) * 6 + 2 * listInset);
	frame->paintOn([=](QPainter &p) { BoxParts::PaintCard(p, frame->rect()); });
	const auto scroll = Ui::CreateChild<Ui::ScrollArea>(
		frame,
		st::boxScroll);
	auto listContent = object_ptr<Ui::VerticalLayout>(scroll);
	const auto card = listContent.data();
	Ui::AddSkip(card, listInset);
	const auto updatePreview = [=] {
		state->shape = S::Int(KeyFor(state->category));
		state->masked = MaskPhoto(
			state->photo,
			PreviewPath(state->category, state->shape));
		preview->update();
		state->previewChanged.fire({});
	};
	const auto chooseShape = [=](int shape) {
		S::SetInt(KeyFor(state->category), shape);
	};
	for (auto shape = 0; shape != int(Names().size()); ++shape) {
		const auto row = card->add(
			object_ptr<SelectionButton>(card, false),
			QMargins(s(8), rowInset, s(8), rowInset));
		state->shapes.push_back(row);
		row->resize(row->width(), rowHeight);
		const auto label = U(Names()[shape]);
		row->setAccessibleName(label);
		row->setClickedCallback([=] { chooseShape(shape); });
		row->paintOn([=](QPainter &p) {
			const auto chosen = (state->shape == shape);
			const auto surface = QRectF(row->rect());
			const auto outline = PillPath(surface);
			auto hq = PainterHighQualityEnabler(p);
			if (chosen || row->hasFocus() || row->isOver()) {
				p.fillPath(outline, (chosen ? st::lightButtonBgOver : st::windowBgOver)->b);
			}
			p.save();
			p.setClipPath(outline);
			row->paintRipple(p, 0, 0);
			p.restore();
			const auto shapeSize = s(24);
			const auto mark = row->myrtlrect(
				s(14), (row->height() - shapeSize) / 2, shapeSize, shapeSize);
			const auto ink = chosen ? st::windowActiveTextFg : st::windowFg;
			auto transform = QTransform();
			transform.translate(mark.x(), mark.y());
			transform.scale(shapeSize, shapeSize);
			p.fillPath(transform.map(PreviewPath(state->category, shape)), ink->b);

			const auto labelRect = row->myrtlrect(
				s(52), 0, std::max(0, row->width() - s(96)), row->height());
			p.setPen(ink->p);
			p.setFont(st::normalFont->f);
			p.drawText(labelRect, Qt::AlignVCenter | (rtl() ? Qt::AlignRight : Qt::AlignLeft),
				st::normalFont->elided(label, labelRect.width()));
			if (chosen) {
				const auto check = row->myrtlrect(row->width() - s(34), 0, s(22), row->height());
				p.setPen(ink->p);
				PaintCheck(p, QRectF(check).center(), s(2));
			}
		});
		state->previewChanged.events() | rpl::on_next([=] {
			row->setSelected(state->shape == shape);
			row->update();
		}, row->lifetime());
		base::install_event_filter(row, [=](not_null<QEvent*> event) {
			using Result = base::EventFilterResult;
			if (event->type() == QEvent::FocusIn || event->type() == QEvent::FocusOut) {
				row->update();
			}
			if (event->type() != QEvent::KeyPress) {
				return Result::Continue;
			}
			const auto key = static_cast<QKeyEvent*>(event.get())->key();
			if (key != Qt::Key_Up && key != Qt::Key_Down) {
				return Result::Continue;
			}
			const auto next = std::clamp(
				shape + (key == Qt::Key_Down ? 1 : -1),
				0, int(state->shapes.size()) - 1);
			chooseShape(next);
			const auto selected = state->shapes[next];
			selected->setFocus(Qt::TabFocusReason);
			const auto top = selected->y();
			scroll->scrollToY(top, top + selected->height());
			return Result::Cancel;
		});
	}

	Ui::AddSkip(card, listInset);
	scroll->setOwnedWidget(std::move(listContent));
	frame->sizeValue() | rpl::on_next([=](QSize size) {
		const auto bounds = QRect(QPoint(), size);
		auto mask = QPainterPath();
		const auto radius = BoxParts::CardRadius();
		mask.addRoundedRect(QRectF(bounds), radius, radius);
		scroll->setGeometry(bounds);
		scroll->setMask(QRegion(mask.toFillPolygon().toPolygon()));
		// This scroll area has no frame or native scroll bars. Its viewport
		// can still have the old size while the box is hidden.
		card->resizeToWidth(size.width());
	}, frame->lifetime());
	scroll->show();
	const auto select = [=](int index) {
		state->category = index;
		updatePreview();
		for (auto i = 0; i != int(state->buttons.size()); ++i) {
			state->buttons[i]->setSelected(i == index);
		}
		scroll->scrollToY(0);
	};
	const auto categoryIcons = std::array{
		&st::menuIconProfile,
		&st::menuIconBot,
		&st::menuIconGroups,
		&st::menuIconChannel,
		&st::menuIconTopics,
	};
	for (auto i = 0; i != int(kCategoryNames.size()); ++i) {
		const auto button = Ui::CreateChild<SelectionButton>(tabs, true);
		state->buttons[i] = button;
		const auto label = U(Lang::Tr(kCategoryNames[i]));
		button->setAccessibleName(label);
		button->setClickedCallback([=] { select(i); });
		button->paintOn([=](QPainter &p) {
			const auto chosen = state->category == i;
			const auto cap = button->height() / 2.;
			const auto inner = s(8);
			const auto start = (i == 0) ? cap : inner;
			const auto end = (i + 1 == int(kCategoryNames.size())) ? cap : inner;
			const auto rect = QRectF(button->rect());
			const auto outline = chosen
				? PillPath(rect)
				: SegmentPath(rect, rtl() ? end : start, rtl() ? start : end);
			auto hq = PainterHighQualityEnabler(p);
			const auto hover = button->hasFocus() || button->isOver();
			const auto base = hover ? st::lightButtonBgOver : st::windowBgOver;
			const auto bg = chosen
				? st::activeButtonBg->c
				: anim::color(base, st::activeButtonBg, 0.14);
			p.fillPath(outline, bg);
			p.save();
			p.setClipPath(outline);
			button->paintRipple(p, 0, 0);
			p.restore();
			const auto ink = chosen ? st::activeButtonFg : st::windowFg;
			const auto slot = s(16);
			const auto gap = s(6);
			const auto name = st::semiboldFont->elided(
				label, std::max(0, button->width() - slot - gap - s(8)));
			const auto textWidth = st::semiboldFont->width(name);
			const auto left = (button->width() - slot - gap - textWidth) / 2;
			const auto glyph = button->myrtlrect(
				left, (button->height() - slot) / 2, slot, slot);
			if (chosen) {
				p.setPen(ink->p);
				PaintCheck(p, QRectF(glyph).center(), s(2));
			} else {
				p.drawImage(glyph, categoryIcons[i]->instance(ink->c));
			}
			const auto text = button->myrtlrect(left + slot + gap, 0, textWidth, button->height());
			p.setPen(ink->p);
			p.setFont(st::semiboldFont->f);
			p.drawText(text, Qt::AlignCenter, name);
		});
		base::install_event_filter(button, [=](not_null<QEvent*> event) {
			using Result = base::EventFilterResult;
			if (event->type() == QEvent::FocusIn || event->type() == QEvent::FocusOut) {
				button->update();
			}
			if (event->type() != QEvent::KeyPress) {
				return Result::Continue;
			}
			const auto key = static_cast<QKeyEvent*>(event.get())->key();
			if (key != Qt::Key_Left && key != Qt::Key_Right) {
				return Result::Continue;
			}
			const auto count = int(kCategoryNames.size());
			const auto step = ((key == Qt::Key_Right) != rtl()) ? 1 : -1;
			const auto index = (i + step + count) % count;
			select(index);
			state->buttons[index]->setFocus(Qt::TabFocusReason);
			return Result::Cancel;
		});
	}
	tabs->widthValue() | rpl::on_next([=](int width) {
		const auto gap = s(2);
		const auto count = int(kCategoryNames.size());
		const auto available = std::max(0, width - (count - 1) * gap);
		for (auto i = 0; i != count; ++i) {
			const auto start = i * available / count;
			const auto end = (i + 1) * available / count;
			state->buttons[i]->setGeometryToLeft(
				start + i * gap, 0, end - start, tabs->height(), width);
		}
	}, tabs->lifetime());

	S::Changed() | rpl::on_next([=](const QString &key) {
		if (key == KeyFor(state->category)) {
			updatePreview();
		}
	}, box->lifetime());
	style::PaletteChanged() | rpl::on_next([=] {
		preview->update();
		card->update();
		for (const auto button : state->buttons) {
			button->update();
		}
	}, box->lifetime());
	select(0);
	box->setFocusCallback([=] { state->buttons[state->category]->setFocus(Qt::OtherFocusReason); });
}

} // namespace

void RegisterSettings() {
	auto choices = QStringList();
	for (const auto name : Names()) {
		choices.push_back(U(name));
	}
	const auto add = [&](int type, const char *title) {
		S::Register({
			.key = KeyFor(type),
			.section = U(Mogram::Lang::Tr("Формы аватарок")),
			.title = U(title),
			.kind = S::Kind::Choice,
			.defaultValue = 0,
			.choices = choices,
			.category = u"look"_q,
			.sectionIcon = u"person"_q,
			.hidden = true,
		});
	};
	for (auto i = 0; i != int(kCategoryNames.size()); ++i) {
		add(i, Lang::Tr(kCategoryNames[i]));
	}
	S::Register({
		.key = u"avatar.customize"_q,
		.section = U(Lang::Tr("Оформление")),
		.title = U(Lang::Tr("Настроить формы аватарок")),
		.description = U(Lang::Tr("Выберите форму отдельно для людей, ботов, групп, каналов и форумов.")),
		.kind = S::Kind::String,
		.defaultValue = QString(),
		.category = u"look"_q,
		.sectionIcon = u"person"_q,
		.action = [] {
			if (const auto window = Core::App().activeWindow()) {
				window->show(Box(AvatarShapesBox));
			}
		},
	});
}

int ShapeFor(not_null<const PeerData*> peer) {
	const auto type = peer->isUser()
		? (peer->asUser()->isBot() ? 1 : 0)
		: peer->isForum()
		? kForumCategory
		: peer->isChat()
		? 2
		: peer->isMegagroup()
		? 2
		: peer->isChannel()
		? 3
		: 0;
	return std::clamp(S::Int(KeyFor(type)), 0, int(Names().size()) - 1);
}

int Current() {
	return CurrentShape;
}

Scope::Scope(int shape) : _old(CurrentShape) {
	CurrentShape = shape;
}

Scope::~Scope() {
	CurrentShape = _old;
}

QImage ApplyShape(const QImage &square, int shape) {
	return MaskPhoto(square, UnitPath(shape));
}

void PaintDecoration(
		QPainter &painter,
		const PeerData *peer,
		const QRect &avatar,
		bool profile) {
	if (!peer || avatar.isEmpty() || ToiletMode == Toilets::Off) {
		return;
	}
	const auto user = peer->asUser();
	const auto original = user
		&& !user->username().compare(u"litteraliy"_q, Qt::CaseInsensitive);
	const auto badge = (ToiletMode == Toilets::Verified)
		? peer->botVerifyDetails()
		: nullptr;
	const auto verified = ToiletMode == Toilets::Verified
		&& (peer->isVerified()
			|| (badge && badge->iconId)
			|| (user && Mogram::Badges::Synthetic(const_cast<UserData*>(user)).iconId));
	if (!original && !verified) {
		return;
	}
	const auto &image = ToiletImage();
	if (image.isNull()) {
		return;
	}
	// Keep the base on the hairline, even when a cached avatar has no
	// padding above it. Fit the full image into the available height.
	const auto bottom = avatar.top() + avatar.height() / (profile ? 8 : 3);
	const auto top = std::max(
		painter.window().top(),
		avatar.top() - avatar.height() / (profile ? 2 : 5));
	const auto availableHeight = bottom - top;
	if (availableHeight <= 0) {
		return;
	}
	const auto size = image.size().scaled(
		QSize(avatar.width() * (profile ? 2 : 3) / 5, availableHeight),
		Qt::KeepAspectRatio);
	if (size.isEmpty()) {
		return;
	}
	const auto position = QPoint(
		avatar.x() + (avatar.width() - size.width()) / 2,
		bottom - size.height());
	painter.save();
	painter.setRenderHint(QPainter::SmoothPixmapTransform);
	painter.drawImage(QRect(position, size), image);
	painter.restore();
}

uint64 DecorationRevision() {
	return ToiletRevision;
}

void ToggleToilets(not_null<Window::SessionController*> controller) {
	if (ToiletMode != Toilets::Verified) {
		SetToilets(Toilets::Verified);
		return;
	}
	controller->show(Box([weak = base::make_weak(controller.get())](
			not_null<Ui::GenericBox*> box) {
		Mogram::BoxParts::RoundLayer(box);
		box->addRow(object_ptr<Ui::FlatLabel>(
			box,
			u"ты ТОЧНО хочешь убрать унитаз? я бы тебе не советовал…"_q,
			st::boxLabel));
		box->addLeftButton(rpl::single(u"да…"_q), [=] {
			const auto strong = weak.get();
			box->closeBox();
			SetToilets(Toilets::Off);
			if (strong) {
				PlayFlush(strong);
				strong->showToast(u"смыто."_q);
			}
		});
		box->addButton(rpl::single(u"НЕТ!"_q), [=] {
			const auto strong = weak.get();
			box->closeBox();
			if (strong) {
				strong->showToast(u"вот и славно… больше не пробуй убрать его."_q);
			}
		}, st::attentionBoxButton);
	}));
}

} // namespace Mogram::Avatar
