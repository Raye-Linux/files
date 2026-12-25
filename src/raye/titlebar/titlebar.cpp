/*
 * SPDX-FileCopyrightText: 2026 techoraye
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "titlebar.h"

#include "captionflat.h"
#include "captionglass.h"
#include "captionretro.h"
#include "tabbar.h"
#include "tabwidth.h"

#include "ui/motion.h"
#include "ui/tokens.h"

#include <KConfigGroup>
#include <KLocalizedString>
#include <KSharedConfig>

#include <QAbstractButton>
#include <QApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QMouseEvent>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QPainterPathStroker>
#include <QRegularExpression>
#include <QTabBar>
#include <QTimer>
#include <QWindow>

#include <cmath>

namespace Raye::Title
{
using Ui::TokenSet;
using Ui::Tokens;

namespace
{
TitleBar::SnapHandler &snapHandler()
{
    static TitleBar::SnapHandler handler;
    return handler;
}

void sendSnapLayouts()
{
    QDBusMessage message = QDBusMessage::createMethodCall(QStringLiteral("org.kde.kglobalaccel"),
                                                          QStringLiteral("/component/kwin"),
                                                          QStringLiteral("org.kde.kglobalaccel.Component"),
                                                          QStringLiteral("invokeShortcut"));
    message.setArguments({QStringLiteral("Raye Snap Layouts")});
    message.setAutoStartService(false);
    QDBusConnection::sessionBus().send(message);
}

// The glass of the Windows 7 look, in the colours of the taskbar
// (ShellTokens.glassSolid) and of the window frame (kdecoration/rayeglass)
// of raye-theme.

bool isGlassLook(const QString &look)
{
    const QString v = look.trimmed().toLower();
    return v == QLatin1String("windows7") || v == QLatin1String("7") || v == QLatin1String("win7");
}

bool isRetroLook(const QString &look)
{
    return look.trimmed().compare(QLatin1String("retro"), Qt::CaseInsensitive) == 0;
}

QColor light(qreal alpha)
{
    return QColor::fromRgbF(1, 1, 1, alpha);
}

void paintGlassRow(QPainter *p, const QRect &row, bool night)
{
    p->fillRect(row, night ? QColor(0x22, 0x32, 0x4B) : QColor(0xA9, 0xC4, 0xE6));
    const QRect upper(row.left(), row.top(), row.width(), row.height() / 2);
    QLinearGradient gloss(upper.topLeft(), upper.bottomLeft());
    gloss.setColorAt(0, light(0.26));
    gloss.setColorAt(1, light(0.08));
    p->fillRect(upper, gloss);
}

// The "+" after the last tab and the three caption buttons. They share the
// hover fade and differ in size, colour and glyph.
class RowButton : public QAbstractButton
{
public:
    enum Kind {
        NewTab,
        Minimize,
        Maximize,
        Close,
    };
    // [Windeco] ButtonStyle of rayerc, drawn like the decoration of the other windows
    enum Style {
        Wide,
        Round,
        Dots,
        Glass,
        Retro,
    };
    // the choices of [Windeco]; 0 is the style's own size
    struct Look {
        Style style = Wide;
        int width = 0;
        // of the disc, the dot or the glass face
        int height = 0;
        int sign = 0;
        bool wideClose = false;
        // Close is red in a window in use without the pointer on it
        bool closeFilled = false;
        QColor close;
        bool operator==(const Look &) const = default;
    };

    RowButton(Kind kind, QWidget *parent)
        : QAbstractButton(parent)
        , m_kind(kind)
        , m_fill(this, [this] {
            update();
        })
    {
        setFocusPolicy(Qt::NoFocus);
        setAttribute(Qt::WA_Hover);
        if (kind == NewTab) {
            setFixedSize(Metrics::newTabSize, Metrics::newTabSize);
        } else {
            setFixedSize(captionSize());
        }
        updateTexts();
    }

    void setMaximized(bool maximized)
    {
        if (m_maximized != maximized) {
            m_maximized = maximized;
            updateTexts();
            update();
        }
    }

    void setLook(const Look &look)
    {
        if (m_look != look) {
            m_look = look;
            update();
        }
    }

    // round buttons, dots and square keys do not touch each other
    bool loose() const
    {
        return m_look.style == Round || m_look.style == Dots || m_look.style == Retro;
    }

    // the title row under the button has a strong colour: signs in one ink
    void setOnColor(const QColor &ink)
    {
        if (m_ink != ink) {
            m_ink = ink;
            update();
        }
    }

    // the room of all the glass buttons in the title row, and whether this
    // is the first of them
    void setGlassRow(const QRect &row, bool first)
    {
        if (m_glassRow != row || m_first != first) {
            m_glassRow = row;
            m_first = first;
            update();
        }
    }

    int glassHeight() const
    {
        return m_look.height > 0 ? m_look.height : CaptionGlass::buttonHeight;
    }

    // the disc of a round button or a dot
    int disc() const
    {
        const int own = m_look.style == Dots ? 14 : 26;
        const int wanted = m_look.height > 0 ? m_look.height : own;
        return m_look.width > 0 ? qMin(wanted, m_look.width - 2) : wanted;
    }

    // the same sizes as the decoration (rayedecorationmetrics of raye-theme)
    QSize captionSize() const
    {
        if (m_look.style == Retro) {
            const int other = m_look.width > 0 ? m_look.width : CaptionRetro::buttonSize;
            const int own = m_kind == Close && m_look.wideClose ? qRound(other * 1.5) : other;
            return QSize(own + CaptionRetro::buttonsSpacing, Metrics::rowHeight);
        }
        if (loose()) {
            const int own = m_look.style == Dots ? 24 - 14 : 34 - 26;
            return QSize(m_look.width > 0 ? m_look.width : own + disc(), Metrics::rowHeight);
        }
        if (m_look.style == Glass) {
            const int other = m_look.width > 0 ? m_look.width : CaptionGlass::maximizeWidth;
            const int close = m_look.wideClose ? qRound(qreal(other) * CaptionGlass::closeWidth / CaptionGlass::maximizeWidth) : other;
            const int minimize = other + CaptionGlass::minimizeWidth - CaptionGlass::maximizeWidth;
            return QSize(m_kind == Close ? close : m_kind == Minimize ? minimize : other, glassHeight());
        }
        const int width = m_look.width > 0 ? m_look.width : Metrics::captionWidth;
        return QSize(m_kind == Close && m_look.wideClose ? qRound(width * 1.5) : width, Metrics::rowHeight);
    }

protected:
    bool event(QEvent *event) override
    {
        switch (event->type()) {
        case QEvent::HoverEnter:
        case QEvent::HoverLeave:
        case QEvent::EnabledChange:
        // the colours differ between a window in use and one that is not
        case QEvent::WindowActivate:
        case QEvent::WindowDeactivate:
            update();
            break;
        default:
            break;
        }
        return QAbstractButton::event(event);
    }

    void paintEvent(QPaintEvent *) override
    {
        const TokenSet &t = Tokens::current();
        const bool hovered = underMouse() && isEnabled();
        const bool pressed = isDown();

        if (m_look.style == Retro && m_kind != NewTab) {
            paintRetro(hovered, pressed);
            return;
        }
        if (loose() && m_kind != NewTab) {
            paintDisc(t, hovered, pressed);
            return;
        }
        if (m_look.style == Glass && m_kind != NewTab) {
            paintGlass(hovered, pressed);
            return;
        }

        QColor fill(Qt::transparent);
        const bool red = m_kind == Close && (hovered || pressed || (m_look.closeFilled && window() && window()->isActiveWindow()));
        if (red) {
            fill = closeFill(t, pressed);
            if (m_look.closeFilled && hovered && !pressed) {
                fill = fill.lighter(118);
            }
        } else if (pressed) {
            fill = m_ink.isValid() ? inked(0.12) : t.color(TokenSet::fillSubtlePressed);
        } else if (hovered) {
            fill = m_ink.isValid() ? inked(0.20) : t.color(TokenSet::fillSubtleHover);
        }
        if (m_fill.target() != fill) {
            // The close red comes in at once, like the decoration's.
            m_fill.setTarget(fill, m_kind == Close ? Ui::Motion::ExitShort : Ui::Motion::Faster);
        }
        const QColor shown = m_fill.value().isValid() ? m_fill.value() : fill;

        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(shown);
        if (m_kind == NewTab) {
            p.drawRoundedRect(QRectF(rect()), Ui::Metrics::radiusControl, Ui::Metrics::radiusControl);
        } else {
            p.drawRect(rect());
        }

        QColor ink = t.color(TokenSet::textPrimary);
        if (m_ink.isValid() && !(red && m_look.closeFilled)) {
            ink = inked(isEnabled() ? 1 : 0.45);
        } else if (!isEnabled()) {
            ink = t.color(TokenSet::textDisabled);
        } else if (red) {
            ink = inkOnClose();
        } else if (m_kind != NewTab && window() && !window()->isActiveWindow()) {
            ink = t.color(TokenSet::textSecondary);
        }
        drawGlyph(&p, ink, height());
    }

private:
    // Every button paints its part of the one row: the lines run on from
    // button to button and stay on whole pixels at any scale.
    void paintGlass(bool hovered, bool pressed)
    {
        const qreal scale = devicePixelRatioF();
        const auto snap = [scale](qreal v) {
            return std::round(v * scale) / scale;
        };
        const bool active = window()->isActiveWindow();
        const qreal bottom = snap(m_glassRow.height());
        const QRectF row(QPointF(snap(m_glassRow.left()), 0), QPointF(snap(m_glassRow.left() + m_glassRow.width()), bottom));
        const QRectF face(QPointF(snap(x()), 0), QPointF(snap(x() + width()), bottom));

        QPainter p(this);
        p.translate(-x(), 0);
        p.setRenderHint(QPainter::Antialiasing);
        p.setClipPath(CaptionGlass::buttonsShape(row));
        CaptionGlass::paintButton(&p, face, m_kind == Close, hovered, pressed, active, m_look.close);
        p.setClipping(false);
        CaptionGlass::paintButtonLines(&p, row, m_first ? QList<qreal>{} : QList<qreal>{face.left()}, Tokens::current().night(), active, scale);
        using CaptionGlass::Sign;
        const Sign sign = m_kind == Minimize ? Sign::Minimize : m_kind == Close ? Sign::Close : m_maximized ? Sign::Restore : Sign::Maximize;
        QColor ink(m_kind == Close && active ? inkOnClose() : QColor(Qt::white));
        ink.setAlphaF(isEnabled() ? 1 : 0.45);
        CaptionGlass::paintSign(&p, CaptionGlass::signShape(sign, face, scale, m_look.sign > 0 ? qreal(m_look.sign) / Metrics::captionGlyph : 1), ink, scale);
    }

    void paintRetro(bool hovered, bool pressed)
    {
        const int size = m_look.height > 0 ? m_look.height : CaptionRetro::buttonSize;
        const QRectF face(CaptionRetro::buttonsSpacing / 2.0, (height() - size) / 2, width() - CaptionRetro::buttonsSpacing, size);
        const bool active = !window() || window()->isActiveWindow();
        QPainter p(this);
        CaptionRetro::paintButton(&p, face, m_kind == Close, hovered, pressed, active, isEnabled(), Tokens::current().night(), m_look.close);
        p.setRenderHint(QPainter::Antialiasing);
        drawGlyph(&p, m_kind == Close ? inkOnClose() : QColor(Qt::white), height());
    }

    void updateTexts()
    {
        QString text;
        switch (m_kind) {
        case NewTab:
            text = i18nc("@action:button", "New tab");
            setToolTip(i18nc("@info:tooltip", "New tab (Ctrl+T)"));
            break;
        case Minimize:
            text = i18nc("@action:button", "Minimize");
            break;
        case Maximize:
            text = m_maximized ? i18nc("@action:button", "Restore down") : i18nc("@action:button", "Maximize");
            break;
        case Close:
            text = i18nc("@action:button", "Close");
            break;
        }
        setAccessibleName(text);
        if (m_kind != NewTab) {
            setToolTip(text);
        }
    }

    QColor closeFill(const TokenSet &t, bool pressed) const
    {
        if (m_look.close.isValid()) {
            return pressed ? m_look.close.darker(120) : m_look.close;
        }
        return t.color(pressed ? TokenSet::captionClosePressed : TokenSet::captionClose);
    }

    QColor inked(qreal alpha) const
    {
        QColor ink = m_ink;
        ink.setAlphaF(alpha);
        return ink;
    }

    // white on the red of Close, dark on a light chosen colour
    QColor inkOnClose() const
    {
        return m_look.close.isValid() && qGray(m_look.close.rgb()) > 160 ? QColor(0x1A, 0x10, 0x28) : QColor(Qt::white);
    }

    // a round button, or a coloured dot whose sign shows under the pointer
    void paintDisc(const TokenSet &t, bool hovered, bool pressed)
    {
        const bool dot = m_look.style == Dots;
        const bool active = !window() || window()->isActiveWindow();
        QColor fill;
        QColor ink = t.color(active ? TokenSet::textPrimary : TokenSet::textSecondary);
        if (dot) {
            fill = !active ? (t.night() ? QColor(0x5C, 0x59, 0x66) : QColor(0xC4, 0xC1, 0xCC))
                : m_kind == Close    ? (m_look.close.isValid() ? m_look.close : QColor(0xE5, 0x48, 0x4D))
                : m_kind == Minimize ? QColor(0xE8, 0xA3, 0x17)
                                     : QColor(0x3D, 0xA8, 0x6B);
            fill = pressed ? fill.darker(125) : fill;
            ink = !active ? QColor(Qt::white) : m_kind == Close && m_look.close.isValid() ? inkOnClose() : QColor(0x14, 0x0C, 0x1E);
        } else if (m_kind == Close && (hovered || pressed)) {
            fill = closeFill(t, pressed);
            ink = inkOnClose();
        } else {
            fill = t.night() ? QColor(Qt::white) : QColor(0x1A, 0x10, 0x28);
            fill.setAlphaF(pressed ? 0.20 : hovered ? 0.15 : 0.08);
        }
        const qreal size = disc();
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(fill);
        p.drawEllipse(QRectF((width() - size) / 2, (height() - size) / 2, size, size));
        if (dot) {
            if (!hovered && !pressed) {
                return;
            }
            p.translate(width() / 2.0, height() / 2.0);
            p.scale(0.7, 0.7);
            p.translate(-width() / 2.0, -height() / 2.0);
        }
        drawGlyph(&p, ink, height());
    }

    // The glyphs of the Raye decoration: 10 px monoline, 1 px strokes on the
    // pixel grid; "+" is 12 px.
    // Centred in the top `room` pixels of the button.
    void drawGlyph(QPainter *p, const QColor &ink, int room) const
    {
        const qreal dpr = devicePixelRatioF();
        const qreal stroke = qMax<qreal>(1.0, qRound(dpr)) / qMax<qreal>(dpr, 0.1);
        const qreal half = stroke / 2;
        const qreal g = m_kind == NewTab ? 12 : m_look.sign > 0 ? m_look.sign : Metrics::captionGlyph;
        auto snap = [dpr](qreal v) {
            return std::round(v * dpr) / dpr;
        };
        const QRectF glyph(snap(width() / 2.0 - g / 2), snap(room / 2.0 - g / 2), g, g);

        QPen pen(ink, stroke);
        pen.setCapStyle(Qt::FlatCap);
        pen.setJoinStyle(Qt::MiterJoin);
        p->setPen(pen);
        p->setBrush(Qt::NoBrush);

        switch (m_kind) {
        case NewTab: {
            pen.setCapStyle(Qt::RoundCap);
            p->setPen(pen);
            const qreal cx = glyph.center().x() + half;
            const qreal cy = glyph.center().y() + half;
            p->drawLine(QPointF(glyph.left(), cy), QPointF(glyph.right(), cy));
            p->drawLine(QPointF(cx, glyph.top()), QPointF(cx, glyph.bottom()));
            break;
        }
        case Minimize: {
            const qreal y = snap(glyph.center().y()) + half;
            p->drawLine(QPointF(glyph.left(), y), QPointF(glyph.right(), y));
            break;
        }
        case Maximize: {
            const qreal radius = 1.5;
            if (m_maximized) {
                // restore: a square with a second one behind it, up and right
                const qreal step = snap(g / 5);
                const QRectF front(glyph.left() + half, glyph.top() + step + half, g - step - stroke, g - step - stroke);
                p->drawRoundedRect(front, radius, radius);
                QPainterPath back;
                back.moveTo(glyph.left() + step + half, glyph.top() + step);
                back.lineTo(glyph.left() + step + half, glyph.top() + half + radius);
                back.arcTo(QRectF(glyph.left() + step + half, glyph.top() + half, 2 * radius, 2 * radius), 180, -90);
                back.lineTo(glyph.right() - half - radius, glyph.top() + half);
                back.arcTo(QRectF(glyph.right() - half - 2 * radius, glyph.top() + half, 2 * radius, 2 * radius), 90, -90);
                back.lineTo(glyph.right() - half, glyph.bottom() - step - half);
                back.lineTo(glyph.right() - step, glyph.bottom() - step - half);
                p->drawPath(back);
            } else {
                p->drawRoundedRect(glyph.adjusted(half, half, -half, -half), radius, radius);
            }
            break;
        }
        case Close: {
            // filled, not drawn as lines: Qt puts a thin diagonal half a
            // pixel off, which leaves the cross grey and crooked
            QPainterPath cross;
            cross.moveTo(glyph.topLeft() + QPointF(half, half));
            cross.lineTo(glyph.bottomRight() - QPointF(half, half));
            cross.moveTo(glyph.topRight() + QPointF(-half, half));
            cross.lineTo(glyph.bottomLeft() + QPointF(half, -half));
            pen.setCapStyle(Qt::RoundCap);
            QPainterPath outline = QPainterPathStroker(pen).createStroke(cross);
            outline.setFillRule(Qt::WindingFill);
            p->fillPath(outline, ink);
            break;
        }
        }
    }

    Kind m_kind;
    Ui::ColorFade m_fill;
    bool m_maximized = false;
    Look m_look;
    bool m_first = false;
    // not valid: the signs have the colours of the text
    QColor m_ink;
    QRect m_glassRow;
};
}

TitleBar::TitleBar(QWidget *parent)
    : QWidget(parent)
    , m_newTab(new RowButton(RowButton::NewTab, this))
    , m_minimize(new RowButton(RowButton::Minimize, this))
    , m_maximize(new RowButton(RowButton::Maximize, this))
    , m_close(new RowButton(RowButton::Close, this))
    , m_snapTimer(new QTimer(this))
{
    setFixedHeight(Metrics::rowHeight);
    setAttribute(Qt::WA_OpaquePaintEvent);
    m_newTab->setObjectName(QStringLiteral("newtab"));
    m_minimize->setObjectName(QStringLiteral("minimize"));
    m_maximize->setObjectName(QStringLiteral("maximize"));
    m_close->setObjectName(QStringLiteral("close"));

    connect(m_newTab, &QAbstractButton::clicked, this, &TitleBar::newTabRequested);
    connect(m_minimize, &QAbstractButton::clicked, this, [this] {
        window()->showMinimized();
    });
    connect(m_maximize, &QAbstractButton::clicked, this, &TitleBar::toggleMaximized);
    connect(m_close, &QAbstractButton::clicked, this, [this] {
        window()->close();
    });

    // Resting on Maximise opens Snap layouts; leaving or pressing cancels.
    m_snapTimer->setSingleShot(true);
    m_snapTimer->setInterval(Metrics::snapLayoutsDelayMs);
    connect(m_snapTimer, &QTimer::timeout, this, [this] {
        if (m_own && m_maximize->underMouse() && !m_maximize->isDown()) {
            requestSnapLayouts();
        }
    });
    m_maximize->installEventFilter(this);
    connect(m_maximize, &QAbstractButton::pressed, m_snapTimer, &QTimer::stop);

    connect(Tokens::instance(), &Tokens::changed, this, [this] {
        updateInk();
        update();
    });
    m_lookWatcher = KConfigWatcher::create(KSharedConfig::openConfig(QStringLiteral("rayeshellrc"), KConfig::NoGlobals));
    connect(m_lookWatcher.data(), &KConfigWatcher::configChanged, this, [this](const KConfigGroup &group) {
        if (group.name() == QLatin1String("Appearance")) {
            readLook();
        }
    });
    m_captions = {m_minimize, m_maximize, m_close};
    m_kwinWatcher = KConfigWatcher::create(KSharedConfig::openConfig(QStringLiteral("kwinrc")));
    m_rayeWatcher = KConfigWatcher::create(KSharedConfig::openConfig(QStringLiteral("rayerc")));
    connect(m_kwinWatcher.data(), &KConfigWatcher::configChanged, this, [this](const KConfigGroup &group) {
        if (group.name() == QLatin1String("org.kde.kdecoration2")) {
            readCaptions();
        }
    });
    connect(m_rayeWatcher.data(), &KConfigWatcher::configChanged, this, [this](const KConfigGroup &group) {
        if (group.name() == QLatin1String("Windeco")) {
            readCaptions();
        }
    });
    readLook();
    setOwnTitleBar(readOwnTitleBar());
    readCaptions();
}

void TitleBar::readCaptions()
{
    const KConfigGroup kwin = m_kwinWatcher->config()->group(QStringLiteral("org.kde.kdecoration2"));
    const QString left = kwin.readEntry("ButtonsOnLeft", QString());
    const QString letters = left + kwin.readEntry("ButtonsOnRight", QStringLiteral("IAX"));
    QList<QAbstractButton *> captions;
    for (const QChar letter : letters) {
        QAbstractButton *b = letter == QLatin1Char('I') ? m_minimize : letter == QLatin1Char('A') ? m_maximize : letter == QLatin1Char('X') ? m_close : nullptr;
        if (b && !captions.contains(b)) {
            captions.append(b);
        }
    }
    // a window can always be closed with the mouse
    if (!captions.contains(m_close)) {
        captions.append(m_close);
    }
    const KConfigGroup frame = m_rayeWatcher->config()->group(QStringLiteral("Windeco"));
    const QString name = frame.readEntry("ButtonStyle", QString());
    const auto size = [&frame](const char *key, int largest) {
        return qBound(0, frame.readEntry(key, 0), largest);
    };
    RowButton::Look look;
    look.style = name == QLatin1String("round") ? RowButton::Round
        : name == QLatin1String("dots")         ? RowButton::Dots
        : name == QLatin1String("glass") || (m_glass && name != QLatin1String("wide")) ? RowButton::Glass
        : m_retro && name != QLatin1String("wide")                                      ? RowButton::Retro
                                                                                        : RowButton::Wide;
    look.width = size("ButtonWidth", 80);
    look.height = size("ButtonHeight", Metrics::rowHeight - 2);
    look.sign = size("SignSize", 20);
    look.wideClose = frame.readEntry("WideClose", QString()) == QLatin1String("yes")
        || (look.style == RowButton::Glass && frame.readEntry("WideClose", QString()) != QLatin1String("no"));
    look.closeFilled = m_flat.closeFilled;
    const QString color = frame.readEntry("CloseColor", QString());
    if (color.size() == 7 && color.startsWith(QLatin1Char('#'))) {
        look.close = QColor::fromString(color);
    }
    for (QAbstractButton *b : std::as_const(captions)) {
        static_cast<RowButton *>(b)->setLook(look);
    }
    m_captions = captions;
    for (QAbstractButton *b : {m_minimize, m_maximize}) {
        b->setVisible(m_own && captions.contains(b) && (b != m_maximize || m_maximizeAllowed));
    }
    m_captionsLeft = left.contains(QLatin1Char('X'));
    relayout();
    update();
}

void TitleBar::readLook()
{
    const QString look = m_lookWatcher->config()->group(QStringLiteral("Appearance")).readEntry("Look", QString());
    const bool glass = isGlassLook(look);
    const bool retro = isRetroLook(look);
    const CaptionFlat::Row flat = CaptionFlat::read(look);
    if (glass == m_glass && retro == m_retro && flat == m_flat) {
        return;
    }
    m_glass = glass;
    m_retro = retro;
    m_flat = flat;
    updateGeometry();
    readCaptions();
}

TitleBar::~TitleBar() = default;

bool TitleBar::readOwnTitleBar()
{
    const KConfigGroup group(KSharedConfig::openConfig(QStringLiteral("dolphinrc")), QStringLiteral("Raye"));
    return ownTitleBarFor(group.readEntry("OwnTitleBar", QString()), decorationHidesTitleBar());
}

bool TitleBar::ownTitleBarFor(const QString &setting, bool decorationHides)
{
    if (setting.compare(QLatin1String("true"), Qt::CaseInsensitive) == 0) {
        return true;
    }
    if (setting.compare(QLatin1String("false"), Qt::CaseInsensitive) == 0) {
        return false;
    }
    return decorationHides;
}

bool TitleBar::decorationHidesTitleBar(const QString &windowClass)
{
    // Only the Raye decoration reads the exceptions of rayerc; with any other
    // one Files would draw its buttons under a second title bar.
    const KConfigGroup kwin(KSharedConfig::openConfig(QStringLiteral("kwinrc")), QStringLiteral("org.kde.kdecoration2"));
    if (kwin.readEntry("library", QString()) != QLatin1String("org.raye.decoration")) {
        return false;
    }
    const KSharedConfig::Ptr rayerc = KSharedConfig::openConfig(QStringLiteral("rayerc"));
    for (int i = 0;; ++i) {
        const QString name = QStringLiteral("Windeco Exception %1").arg(i);
        if (!rayerc->hasGroup(name)) {
            return false;
        }
        const KConfigGroup g = rayerc->group(name);
        // The decoration stops at the first exception that matches.
        const QString pattern = g.readEntry("ExceptionPattern", QString());
        if (!g.readEntry("Enabled", true) || pattern.isEmpty() || g.readEntry("ExceptionType", 0) != 0) {
            continue;
        }
        if (QRegularExpression(pattern).match(windowClass).hasMatch()) {
            return g.readEntry("HideTitleBar", false);
        }
    }
}

void TitleBar::setOwnTitleBar(bool own)
{
    m_own = own;
    m_minimize->setVisible(own && m_captions.contains(m_minimize));
    m_maximize->setVisible(own && m_maximizeAllowed && m_captions.contains(m_maximize));
    m_close->setVisible(own);
    if (!own) {
        m_snapTimer->stop();
    }
    relayout();
}

void TitleBar::setCaption(const QString &text)
{
    m_caption = text;
    // a row with a caption and no tabs (the copy window) has no tab to
    // add: its "+" sat on top of the caption's first letters
    m_newTab->setVisible(m_tabs || m_caption.isEmpty());
    update();
}

void TitleBar::setMaximizeAllowed(bool allowed)
{
    m_maximizeAllowed = allowed;
    m_maximize->setVisible(m_own && allowed && m_captions.contains(m_maximize));
    relayout();
}

void TitleBar::setTabBar(QTabBar *tabBar)
{
    if (m_tabs == tabBar) {
        return;
    }
    if (m_tabs) {
        m_tabs->removeEventFilter(this);
        if (auto *raye = qobject_cast<TabBar *>(m_tabs)) {
            disconnect(raye, nullptr, this, nullptr);
        }
    }
    m_tabs = tabBar;
    m_newTab->setVisible(m_tabs || m_caption.isEmpty());
    if (m_tabs) {
        m_tabs->setParent(this);
        m_tabs->installEventFilter(this);
        m_tabs->show();
        if (auto *raye = qobject_cast<TabBar *>(m_tabs)) {
            connect(raye, &TabBar::titleAreaDoubleClicked, this, [this] {
                if (m_own) {
                    toggleMaximized();
                }
            });
        }
    }
    relayout();
}

QAbstractButton *TitleBar::button(const QString &name) const
{
    for (QAbstractButton *b : {m_newTab, m_minimize, m_maximize, m_close}) {
        if (b->objectName() == name) {
            return b;
        }
    }
    return nullptr;
}

void TitleBar::setSnapLayoutsHandler(const SnapHandler &handler)
{
    snapHandler() = handler;
}

void TitleBar::requestSnapLayouts()
{
    if (snapHandler()) {
        snapHandler()();
    } else {
        sendSnapLayouts();
    }
}

void TitleBar::toggleMaximized()
{
    QWidget *w = window();
    if (w->isMaximized()) {
        w->showNormal();
    } else {
        w->showMaximized();
    }
}

QSize TitleBar::sizeHint() const
{
    return QSize(Metrics::leftMargin + Metrics::tabMaxWidth + Metrics::newTabGap + Metrics::newTabSize + Metrics::minDragSpace + 3 * Metrics::captionWidth,
                 Metrics::rowHeight);
}

QSize TitleBar::minimumSizeHint() const
{
    return QSize(Metrics::leftMargin + Metrics::tabMinWidth + Metrics::newTabGap + Metrics::newTabSize + (m_own ? 3 * Metrics::captionWidth : 0),
                 Metrics::rowHeight);
}

int TitleBar::captionsWidth() const
{
    if (!m_own) {
        return 0;
    }
    int width = captionsMargin();
    for (const QAbstractButton *b : m_captions) {
        if (b != m_maximize || m_maximizeAllowed) {
            width += static_cast<const RowButton *>(b)->captionSize().width();
        }
    }
    return width;
}

// round buttons and dots stand clear of the side of the window
int TitleBar::captionsMargin() const
{
    return static_cast<const RowButton *>(m_close)->loose() ? 6 : 0;
}

QColor TitleBar::flatColor() const
{
    const TokenSet &t = Tokens::current();
    return CaptionFlat::color(m_flat, t.night(), isActiveWindow(), t.color(TokenSet::accent));
}

void TitleBar::updateInk()
{
    QColor ink;
    QColor row;
    if (m_own && m_retro) {
        ink = Qt::white;
    } else if (m_own && m_flat.on) {
        row = flatColor();
        ink = CaptionFlat::ink(row);
    }
    for (QAbstractButton *b : {m_newTab, m_minimize, m_maximize, m_close}) {
        static_cast<RowButton *>(b)->setOnColor(ink);
    }
    if (auto *raye = qobject_cast<TabBar *>(m_tabs)) {
        raye->setOnColor(ink, row);
    }
}

void TitleBar::relayout()
{
    updateInk();
    const int captions = captionsWidth();
    if (m_own) {
        int x = m_captionsLeft ? captionsMargin() : width() - captions;
        const QRect row(x, 0, captions - captionsMargin(), static_cast<RowButton *>(m_close)->glassHeight());
        for (QAbstractButton *b : std::as_const(m_captions)) {
            if (b == m_maximize && !m_maximizeAllowed) {
                continue;
            }
            auto *button = static_cast<RowButton *>(b);
            button->setGlassRow(row, x == row.left());
            button->setFixedSize(button->captionSize());
            button->move(x, 0);
            x += button->width();
        }
    }
    const int before = m_captionsLeft ? captions : 0;

    const int tabsTop = Metrics::rowHeight - Metrics::tabHeight;
    int x = before + Metrics::leftMargin;
    const int room = qMax(0, width() - Metrics::leftMargin - Metrics::newTabGap - Metrics::newTabSize - Metrics::minDragSpace - captions);
    if (m_tabs) {
        if (auto *raye = qobject_cast<TabBar *>(m_tabs)) {
            raye->setAvailableWidth(room);
        }
        const int w = qMin(m_tabs->sizeHint().width(), room);
        m_tabs->setGeometry(x, tabsTop, w, Metrics::tabHeight);
        x += w;
    }
    m_newTab->move(x + Metrics::newTabGap, tabsTop + (Metrics::tabHeight - Metrics::newTabSize) / 2 - 2);
}

bool TitleBar::event(QEvent *event)
{
    if (event->type() == QEvent::LayoutRequest) {
        // The strip changed its size (a tab came, went or grew).
        relayout();
    } else if (event->type() == QEvent::Show) {
        watchWindow();
    } else if (event->type() == QEvent::WindowActivate || event->type() == QEvent::WindowDeactivate) {
        // ActivationChange goes to the window alone
        updateInk();
        update();
    }
    return QWidget::event(event);
}

bool TitleBar::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_maximize) {
        if (event->type() == QEvent::Enter && m_own) {
            m_snapTimer->start();
        } else if (event->type() == QEvent::Leave || event->type() == QEvent::Hide) {
            m_snapTimer->stop();
        }
    } else if (watched == m_window) {
        if (event->type() == QEvent::WindowStateChange) {
            updateCaptionStates();
        }
    } else if (watched == m_tabs && event->type() == QEvent::LayoutRequest) {
        relayout();
    } else if (watched == m_tabs && (event->type() == QEvent::Move || event->type() == QEvent::Resize)) {
        // QTabWidget still places the bar it owns when its pages change
        // size; put it back in the row.
        QTimer::singleShot(0, this, &TitleBar::relayout);
    }
    return QWidget::eventFilter(watched, event);
}

void TitleBar::watchWindow()
{
    QWidget *w = window();
    if (w == m_window || w == this) {
        return;
    }
    if (m_window) {
        m_window->removeEventFilter(this);
    }
    m_window = w;
    m_window->installEventFilter(this);
    updateCaptionStates();
}

void TitleBar::updateCaptionStates()
{
    const bool maximized = window()->isMaximized();
    static_cast<RowButton *>(m_maximize)->setMaximized(maximized);
}

void TitleBar::paintEvent(QPaintEvent *event)
{
    QPainter p(this);
    if (m_glass && m_own) {
        paintGlassRow(&p, rect(), Tokens::current().night());
    } else if (m_retro && m_own) {
        CaptionRetro::paintRow(&p, rect(), Tokens::current().night(), isActiveWindow());
    } else if (m_flat.on && m_own) {
        p.fillRect(event->rect(), flatColor());
    } else {
        p.fillRect(event->rect(), Tokens::current().color(TokenSet::bgBase));
    }
    if (!m_caption.isEmpty()) {
        const int captions = captionsWidth();
        const int left = Metrics::leftMargin + 4 + (m_captionsLeft ? captions : 0);
        const QRect room(left, 0, width() - Metrics::leftMargin - 4 - captions, Metrics::rowHeight);
        p.setPen(m_retro && m_own ? light(isActiveWindow() ? 1 : 0.85) : m_flat.on && m_own ? CaptionFlat::ink(flatColor()) : Tokens::current().color(isActiveWindow() ? TokenSet::textPrimary : TokenSet::textSecondary));
        p.drawText(room, Qt::AlignVCenter | Qt::AlignLeft | Qt::TextSingleLine, p.fontMetrics().elidedText(m_caption, Qt::ElideRight, room.width()));
    }
}

void TitleBar::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    relayout();
}

void TitleBar::mousePressEvent(QMouseEvent *event)
{
    // Empty space of the row: it moves the window once the pointer travels.
    if (m_own && event->button() == Qt::LeftButton) {
        m_pressed = true;
        m_pressPos = event->position().toPoint();
        event->accept();
        return;
    }
    // A right click would open the window menu on Windows; KWin offers no
    // way for an application to open it, so nothing happens.
    QWidget::mousePressEvent(event);
}

void TitleBar::mouseMoveEvent(QMouseEvent *event)
{
    if (m_pressed && (event->buttons() & Qt::LeftButton)
        && (event->position().toPoint() - m_pressPos).manhattanLength() >= QApplication::startDragDistance()) {
        m_pressed = false;
        if (QWindow *handle = window()->windowHandle()) {
            handle->startSystemMove();
        }
        event->accept();
        return;
    }
    QWidget::mouseMoveEvent(event);
}

void TitleBar::mouseReleaseEvent(QMouseEvent *event)
{
    m_pressed = false;
    QWidget::mouseReleaseEvent(event);
}

void TitleBar::mouseDoubleClickEvent(QMouseEvent *event)
{
    if (m_own && event->button() == Qt::LeftButton) {
        m_pressed = false;
        toggleMaximized();
        event->accept();
        return;
    }
    QWidget::mouseDoubleClickEvent(event);
}

void TitleBar::changeEvent(QEvent *event)
{
    QWidget::changeEvent(event);
    switch (event->type()) {
    case QEvent::ParentChange:
        watchWindow();
        break;
    case QEvent::ActivationChange:
        // Caption glyphs dim while the window is in the background.
        update();
        for (QAbstractButton *b : {m_minimize, m_maximize, m_close}) {
            b->update();
        }
        break;
    default:
        break;
    }
}

}

