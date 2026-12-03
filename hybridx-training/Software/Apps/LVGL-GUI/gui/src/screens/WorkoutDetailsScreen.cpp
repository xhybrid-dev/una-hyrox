/**
 ******************************************************************************
 * @file    WorkoutDetailsScreen.cpp
 * @brief   A workout in full (see the header).
 ******************************************************************************
 */

#include "gui/screens/WorkoutDetailsScreen.hpp"
#include "gui/screens/ScreenManager.hpp"
#include "gui/theme/Theme.hpp"
#include "gui/WorkoutUi.hpp"

#include "SDK/Workout/StepLabel.hpp"
#include "PlanText.hpp"   // X Training: header-only
#include "ReviewText.hpp"   // X Training (TP8): header-only
#include "TimeText.hpp"

#include "Commands.hpp"

#include <cstdio>
#include <cstring>

namespace Color = SDK::GUI::Color;
using Style = WheelMenu::Item::Style;
using F     = Theme::Font;

namespace
{
constexpr int32_t kName1Y = 66;
constexpr int32_t kName2Y = 94;
} // namespace

WorkoutDetailsScreen::WorkoutDetailsScreen(Model& model, Source source)
    : Screen(model)
    , mSource(source)
{
}

WorkoutDetailsScreen::~WorkoutDetailsScreen() = default;

void WorkoutDetailsScreen::build()
{
    mMenuBox = Theme::container(mRoot, 0, 0, 240, 240);
    mButtons = std::make_unique<Widgets::Buttons>(mRoot);
    // View only: R2 goes back.
    mButtons->set(Widgets::Buttons::NONE, Widgets::Buttons::NONE,
                  Widgets::Buttons::NONE, Widgets::Buttons::WHITE);
    mTitle = std::make_unique<Widgets::Title>(mRoot, plan() ? "TODAY" : "DETAILS");
    mInfo  = Theme::label(mRoot, F::Italic18, "", 35, 57, 170, LV_TEXT_ALIGN_CENTER, Color::TEAL);

    if (plan()) {
        mStack.init(mRoot);
        return;
    }
    mName1.init(mRoot, F::SemiBold25, Color::WHITE);
    mName2.init(mRoot, F::SemiBold25, Color::WHITE);
    mTotals.init(mRoot, F::Italic18, Color::GRAY);
    mDivider = Theme::box(mRoot, 40, 0, 160, 3, Color::TEAL);
    for (WorkoutLabel& line : mDesc) {
        line.init(mRoot, F::Medium18, Color::WHITE);
    }
}

void WorkoutDetailsScreen::onShow()
{
    mModel.resetIdleTimer();
    mImperial = mModel.isUnitsImperial();
    mGpsFix   = mModel.hasGpsFix();
    showFirstPage(true);
    if (mSource == Source::Today) {
        setPlanPage();
        return;
    }
    if (mSource == Source::Day) {
        mStack.set(nullptr, 0);   // until the service's word on the day arrives
        mModel.requestPlan(CustomMessage::PlanRequest::Day, mModel.getChosenDay());
        return;
    }

    const SDK::Workout::Library* lib = mModel.getWorkoutLibrary();
    const uint16_t chosen = mModel.getChosenWorkout();
    if (lib != nullptr && chosen < lib->size()) {
        setEntry(lib->entry(chosen));
        // The steps follow once the service has read the file.
        mModel.requestWorkoutDetails(chosen);
    }
}

void WorkoutDetailsScreen::onWorkoutDetails()
{
    setProgram(mModel.getWorkoutDetails());
}

void WorkoutDetailsScreen::setEntry(const SDK::Workout::Library::Entry& entry)
{
    // The name over up to two lines, then the totals under the last one.
    char name[64];
    char line1[64];
    char line2[64];
    WorkoutUi::toText(entry.name, name, sizeof(name));
    WorkoutUi::wrapTwo(name, line1, line2, sizeof(line1), mName1.font(),
                       WorkoutUi::lineWidth(kName1Y - 15, kName1Y + 15),
                       WorkoutUi::lineWidth(kName2Y - 15, kName2Y + 15));
    mName1.setText(line1);
    mName2.setText(line2);
    const bool twoLines = line2[0] != '\0';
    mName1.setAnchor(120, kName1Y);
    mName2.setAnchor(120, kName2Y);

    const int32_t y = twoLines ? kName2Y : kName1Y;
    char totals[32];
    WorkoutUi::formatTotals(entry, mImperial, totals, sizeof(totals));
    mTotals.setAnchor(120, y + 26);
    mTotals.setText(totals);
    lv_obj_set_y(mDivider, y + 45);
    mDescY = y + 70;
    for (int k = 0; k < 3; ++k) {
        mDesc[k].setAnchor(120, mDescY + 24 * k);
    }
}

void WorkoutDetailsScreen::setProgram(const SDK::Workout::Program* program)
{
    mProgram  = program;
    mRowCount = 0;
    mMenu.reset();
    lv_obj_clean(mMenuBox);
    // The last workout's rows, now the wheel that pointed into them is gone.
    mRows.reset();
    mItems.reset();
    mText.reset();
    if (mProgram == nullptr) {
        // The file could not be read: the first page keeps only what the
        // list knew, and there are no steps to go to.
        if (!plan()) {
            for (WorkoutLabel& line : mDesc) {
                line.setText("");
            }
        }
        return;
    }
    if (!plan()) {
        setDescription();
    }
    buildRows();
}

void WorkoutDetailsScreen::setDescription()
{
    // The description, word-wrapped over three lines and cut after the last:
    // no more of it than three lines can hold.
    char text[160];
    WorkoutUi::toText(mProgram->description, text, sizeof(text));
    const char* rest = text;
    for (int k = 0; k < 3; ++k) {
        const int32_t cy = mDescY + 24 * k;
        const int32_t w  = WorkoutUi::lineWidth(cy - 11, cy + 11);
        while (*rest == ' ') {
            ++rest;
        }
        char line[64];
        if (k == 2) {
            std::strncpy(line, rest, sizeof(line) - 1);
            line[sizeof(line) - 1] = '\0';
            WorkoutUi::fitWidth(line, sizeof(line), mDesc[k].font(), w);
        } else {
            // wrapTwo lays the first line; what is left carries on below.
            char after[64];
            rest += WorkoutUi::wrapTwo(rest, line, after, sizeof(line), mDesc[k].font(), w, 32767);
        }
        mDesc[k].setText(line);
    }
}

void WorkoutDetailsScreen::buildRows()
{
    // Rows in reading order: each repeat heads the steps it repeats, outer
    // repeats first; a repeat step itself comes after its block in the file.
    // Each step makes one row at most.
    const uint16_t n = mProgram->stepCount;
    const uint16_t maxRows = n < SDK::Workout::kMaxSteps ? n : SDK::Workout::kMaxSteps;
    mRows = std::make_unique<Row[]>(maxRows);
    for (uint16_t i = 0; i < n && mRowCount < maxRows; ++i) {
        for (uint16_t r = n; r-- > i;) {
            const SDK::Workout::Step& s = mProgram->steps[r];
            if (s.end == SDK::Workout::StepEnd::Repeat && s.repeatFrom == i && mRowCount < maxRows) {
                mRows[mRowCount++] = Row{ r, true };
            }
        }
        if (mProgram->steps[i].end != SDK::Workout::StepEnd::Repeat && mRowCount < maxRows) {
            mRows[mRowCount++] = Row{ i, false };
        }
    }
    if (mRowCount == 0) {
        return;
    }

    mItems = std::make_unique<WheelMenu::Item[]>(mRowCount);
    mText  = std::make_unique<RowText[]>(mRowCount);
    for (uint16_t row = 0; row < mRowCount; ++row) {
        RowText& t = mText[row];
        rowText(row, t.itemLabel, t.itemTip, sizeof(t.itemLabel));
        std::memcpy(t.label, t.itemLabel, sizeof(t.label));
        std::memcpy(t.tip, t.itemTip, sizeof(t.tip));
        WorkoutUi::fitWidth(t.label, sizeof(t.label), Theme::font(F::SemiBold30), 200);
        WorkoutUi::fitWidth(t.tip, sizeof(t.tip), Theme::font(F::Italic18), 200);
        mItems[row] = { Style::Tip, t.label, t.itemLabel, nullptr, t.tip, Color::TEAL };
        mItems[row].itemTip = t.itemTip;
    }
    mMenu = std::make_unique<WheelMenu>(mMenuBox, mItems.get(), mRowCount);
    // The steps run from first to last: nothing shows past either end.
    mMenu->setCircular(false);
    mMenu->setSlideMidCallback(
        [](void* ctx, uint16_t target) { static_cast<WorkoutDetailsScreen*>(ctx)->showRow(target); }, this);
    showFirstPage(mFirstPage);
}

void WorkoutDetailsScreen::showFirstPage(bool show)
{
    mFirstPage = show;
    Theme::setHidden(mMenuBox, show);
    if (plan()) {
        mStack.setVisible(show);
        if (show) {
            Theme::setHidden(mInfo, true);
            mTitle->setText(mTodayTitle);
        } else if (mMenu) {
            showRow(mMenu->selected());
        }
        return;
    }
    mName1.setVisible(show);
    mName2.setVisible(show);
    mTotals.setVisible(show);
    Theme::setHidden(mDivider, !show);
    for (WorkoutLabel& line : mDesc) {
        line.setVisible(show);
    }
    if (show) {
        Theme::setHidden(mInfo, true);
        mTitle->setText("DETAILS");
    } else if (mMenu) {
        showRow(mMenu->selected());
    }
}

void WorkoutDetailsScreen::showRow(uint16_t row)
{
    if (mProgram == nullptr || row >= mRowCount) {
        return;
    }
    snprintf(mTitleText, sizeof(mTitleText), "%u/%u", static_cast<unsigned>(row + 1),
             static_cast<unsigned>(mRowCount));
    mTitle->setText(mTitleText);

    // The info line: the step's notes, else the repeats it is in.
    const Row& r = mRows[row];
    const SDK::Workout::Step& s = mProgram->steps[r.step];
    const uint16_t from = r.repeat ? s.repeatFrom : r.step;
    char context[32] = "";
    size_t len = 0;
    for (uint16_t k = r.repeat ? static_cast<uint16_t>(r.step + 1) : 0; k < mProgram->stepCount; ++k) {
        const SDK::Workout::Step& o = mProgram->steps[k];
        // A repeat encloses this row if its block starts at or before it and
        // the repeat step itself comes after it.
        const bool encloses = o.end == SDK::Workout::StepEnd::Repeat && o.repeatFrom <= from && k > r.step;
        if (!encloses || len + 8 >= sizeof(context)) {
            continue;
        }
        if (o.repeatCount == SDK::Workout::kRepeatForever) {
            len += static_cast<size_t>(snprintf(context + len, sizeof(context) - len, "%sopen",
                                                len ? " in " : r.repeat ? "in " : ""));
        } else {
            len += static_cast<size_t>(snprintf(context + len, sizeof(context) - len, "%sx%lu",
                                                len ? " in " : r.repeat ? "in " : "",
                                                static_cast<unsigned long>(o.repeatCount)));
        }
    }
    char info[64];
    if (!r.repeat && s.notes[0] != '\0') {
        WorkoutUi::toText(s.notes, info, sizeof(info));
    } else {
        snprintf(info, sizeof(info), "%s", context);
    }
    WorkoutUi::fitWidth(info, sizeof(info), Theme::font(F::Italic18), 170);
    lv_label_set_text(mInfo, info);
    Theme::setHidden(mInfo, info[0] == '\0');
}

void WorkoutDetailsScreen::rowText(uint16_t row, char* label, char* tip, size_t cap) const
{
    label[0] = '\0';
    tip[0]   = '\0';
    if (mProgram == nullptr || row >= mRowCount) {
        return;
    }
    const Row& r = mRows[row];
    const SDK::Workout::Step& s = mProgram->steps[r.step];

    if (r.repeat) {
        // "Repeat x5", and how many steps it repeats.
        if (s.repeatCount == SDK::Workout::kRepeatForever) {
            snprintf(label, cap, "Repeat");
            snprintf(tip, cap, "Open");
        } else {
            // The steps it repeats, not counting the repeats inside it.
            unsigned steps = 0;
            for (uint16_t k = s.repeatFrom; k < r.step; ++k) {
                steps += mProgram->steps[k].end != SDK::Workout::StepEnd::Repeat ? 1u : 0u;
            }
            snprintf(label, cap, "Repeat x%u", static_cast<unsigned>(s.repeatCount));
            snprintf(tip, cap, "%u steps", steps);
        }
        return;
    }

    // The duration, or the kind of step when it has none.
    char text[40];
    SDK::Workout::stepDuration(s, mImperial, text, sizeof(text));
    const bool hasDuration = text[0] != '\0';
    snprintf(label, cap, "%s", hasDuration ? text : WorkoutUi::kindLabel(static_cast<uint8_t>(s.intensity)));

    // The target, else the kind of step, else Open. On a treadmill a speed target is a belt speed:
    // the one assumed for the step where it has one (X Training's plan days), else its band.
    SDK::Workout::stepTarget(s, mImperial, text, sizeof(text));
    if (plan() && mModel.getSettings().treadmill && s.target == SDK::Workout::Target::Speed) {
        const uint16_t* belt = mModel.getWorkoutBelt();
        XTraining::PlanText::beltTarget(belt != nullptr ? belt[r.step] : 0u, true, s.speedLowMmps, s.speedHighMmps,
                                        mImperial, text, sizeof(text));
    }
    if (text[0] != '\0') {
        snprintf(tip, cap, "%s", text);
    } else if (hasDuration) {
        snprintf(tip, cap, "%s", WorkoutUi::kindLabel(static_cast<uint8_t>(s.intensity)));
    } else {
        snprintf(tip, cap, "Open");
    }
}

void WorkoutDetailsScreen::back()
{
    ScreenManager::instance().goTo(mModel.isDetailsFromToday() ? ScreenId::WorkoutToday : ScreenId::WorkoutMenu);
}

void WorkoutDetailsScreen::onKey(uint8_t code)
{
    namespace Btn = SDK::GUI::Button;
    switch (code) {
        case Btn::L2:
            if (mFirstPage) {
                if (mMenu) {
                    mMenu->select(0);
                    showFirstPage(false);
                }
            } else if (mMenu) {
                mMenu->next();  // stops at the last step
            }
            break;
        case Btn::L1:
            if (!mFirstPage && mMenu) {
                if (mMenu->selected() == 0) {
                    showFirstPage(true);
                } else {
                    mMenu->prev();
                }
            }
            break;
        case Btn::R1:
            if (plan() && todayStartable()) {
                startToday();
            } else if (mSource == Source::Day && planInfo().movable != 0) {
                mModel.setMoveDay(planInfo().date);   // a missed day: do it today? (the offer screen asks)
                ScreenManager::instance().goTo(ScreenId::PlanOffer);
            } else if (mSource == Source::Today) {
                using Info = CustomMessage::PlanTodayInfo;
                const uint8_t status = mModel.getPlanToday().status;
                if (status == Info::PhoneAsks) {
                    ScreenManager::instance().goTo(ScreenId::PlanAsk);
                } else if (status == Info::Offer || status == Info::PaceAsk) {
                    mModel.setMoveDay(0);   // Today's own question, not a day page's
                    ScreenManager::instance().goTo(ScreenId::PlanOffer);   // TP5: yes or no, update or keep
                } else if (status == Info::Paused) {
                    mModel.planAction(CustomMessage::PlanAction::Resume);   // TP5
                }
            }
            break;
        case Btn::R2:
            if (mSource == Source::Today) {
                mModel.clearPlanNotice();
                ScreenManager::instance().goTo(ScreenId::Main);
            } else if (mSource == Source::Day) {
                ScreenManager::instance().goTo(ScreenId::PlanWeek);
            } else {
                back();
            }
            break;
        default:
            break;
    }
}

// -- X Training: today -------------------------------------------------------------------

void WorkoutDetailsScreen::onWorkoutList()
{
    if (mSource == Source::Today) {
        setPlanPage();   // the service's word on today, again
    }
}

void WorkoutDetailsScreen::onPlanDay()
{
    if (mSource == Source::Day) {
        setPlanPage();
    }
}

const CustomMessage::PlanTodayInfo& WorkoutDetailsScreen::planInfo() const
{
    return mSource == Source::Day ? mModel.getPlanDay() : mModel.getPlanToday();
}

void WorkoutDetailsScreen::onGpsFix(bool acquired)
{
    mGpsFix = acquired;
}

bool WorkoutDetailsScreen::todayStartable() const
{
    using Info = CustomMessage::PlanTodayInfo;
    const Info& t = planInfo();
    if (t.date == 0 || t.date != mModel.todayDate()) {
        return false;   // another day of the week: its steps, not a start (moves are TP5's)
    }
    return t.status == Info::Session || t.status == Info::Done;
}

bool WorkoutDetailsScreen::todayRests() const
{
    // From This week's row for today (the day page is opened from it); Today's own status otherwise.
    const CustomMessage::PlanWeekInfo& w = mModel.getPlanWeek();
    for (const auto& d : w.day) {
        if (w.ok && d.date != 0 && d.date == mModel.todayDate()) {
            return static_cast<XTraining::Kind>(d.kind) == XTraining::Kind::Rest;
        }
    }
    return mModel.getPlanToday().status == CustomMessage::PlanTodayInfo::RestDay;
}

const char* WorkoutDetailsScreen::pastLine(const CustomMessage::PlanTodayInfo& t, char* buf, size_t cap) const
{
    // What became of an earlier day of this week: its session runs today or later, or R1 does it today.
    if (t.movedTo != 0) {
        if (t.movedTo == mModel.todayDate()) {
            return "Moved to today";
        }
        char day[20];
        XTraining::TimeText::dayDate(t.movedTo, day, sizeof(day));
        snprintf(buf, cap, "Moved to %s", day);
        return buf;
    }
    if (t.movable == 2) {
        return todayRests() ? "R1: do it today" : "R1: swap with today";
    }
    if (t.movable != 0) {
        return t.missed != 0 && t.status != CustomMessage::PlanTodayInfo::Skipped ? "Missed. R1: do it today"
                                                                                : "R1: do it today";
    }
    return t.missed != 0 ? "Missed" : "";
}

void WorkoutDetailsScreen::startToday()
{
    // As Start with a workout armed: the countdown, or first the question when there is no
    // fix. On a treadmill (the main menu's switch) there is no GPS to wait for.
    mModel.armWorkout(Model::kPlanSession);
    mModel.setPendingIntervalsMode(false);
    const bool treadmill = mModel.getSettings().treadmill;
    ScreenManager::instance().goTo(treadmill || mGpsFix ? ScreenId::TrackIntervalsCountdown
                                                        : ScreenId::TrackStartConfirm);
}

void WorkoutDetailsScreen::setPlanPage()
{
    using namespace XTraining;
    using Info = CustomMessage::PlanTodayInfo;
    using Line = TextStack::Line;
    const Info& t = planInfo();
    const Kind kind = static_cast<Kind>(t.kind);
    char (&txt)[TextStack::kMaxLines][48] = mStackText;
    for (auto& line : txt) {
        line[0] = '\0';
    }
    Line lines[TextStack::kMaxLines];
    uint8_t n = 0;
    auto add = [&](const char* text, F font, F smaller, uint32_t color) {
        if (n < TextStack::kMaxLines) {
            lines[n++] = Line{ text, font, smaller, color };
        }
    };
    // Two lines of plain text, wrapped at the face's middle width.
    auto addWrapped = [&](const char* text, uint8_t slot1, uint8_t slot2, uint32_t color) {
        WorkoutUi::wrapTwo(text, txt[slot1], txt[slot2], sizeof(txt[slot1]), Theme::font(F::Medium18), 190, 170);
        add(txt[slot1], F::Medium18, F::Regular16, color);
        add(txt[slot2], F::Medium18, F::Regular16, color);
    };
    auto week = [&](uint8_t slot) {
        if (t.weeks != 0) {
            snprintf(txt[slot], sizeof(txt[slot]), "Week %u of %u", static_cast<unsigned>(t.runWeek + 1),
                     static_cast<unsigned>(t.weeks));
        }
        add(txt[slot], F::Italic18, F::Italic18, Color::TEAL);
    };
    auto next = [&](uint8_t slot) {
        if (t.nextDate == 0) {
            return;
        }
        char day[20];
        TimeText::dayDate(t.nextDate, day, sizeof(day));
        snprintf(txt[slot], sizeof(txt[slot]), "Next: %s", day);
        add(txt[slot], F::Italic18, F::Italic18, Color::TEAL);
        add(PlanText::name(static_cast<Kind>(t.nextKind)), F::Medium18, F::Regular16, Color::WHITE);
        // "100 min, last 20 at half pace": its first part (the day's own page has the rest).
        snprintf(txt[slot + 1], sizeof(txt[0]), "%s", t.nextWhat);
        char* comma = std::strstr(txt[slot + 1], ", ");
        if (comma != nullptr) {
            *comma = '\0';
        }
        add(txt[slot + 1], F::Medium18, F::Regular16, Color::WHITE);
    };
    // A long name or "what" in two at its comma ("Long run, fast finish": "Long run" and "fast
    // finish"), into slots @p a and @p b; false (and nothing) if it has none.
    auto splitAtComma = [&](const char* text, uint8_t a, uint8_t b) {
        const char* comma = std::strstr(text, ", ");
        if (comma == nullptr) {
            return false;
        }
        snprintf(txt[a], sizeof(txt[0]), "%.*s", static_cast<int>(comma - text), text);
        snprintf(txt[b], sizeof(txt[0]), "%s", comma + 2);
        return true;
    };

    switch (t.status) {
        case Info::Session:
        case Info::Done: {
            // The name and what it is for across the middle, where the face is widest; the
            // estimate (at the middle of each step's band) at the foot. When that is more than the
            // face holds whole, the name and the "what" go over two lines at their commas, then
            // the purpose and then the estimate are left out (the text-fit audit checks every kind).
            if (t.plannedSec != 0) {
                const unsigned min = static_cast<unsigned>((t.plannedSec + 30) / 60);
                const uint32_t m = mImperial ? static_cast<uint32_t>(t.plannedM * 1000ull / 1609344ull) : t.plannedM;
                const unsigned tenths = static_cast<unsigned>((m + 50) / 100);
                snprintf(txt[0], sizeof(txt[0]), "%u.%u %s, %u min", tenths / 10, tenths % 10,
                         mImperial ? "mi" : "km", min);
            }
            const char* purpose = t.status == Info::Done ? (mSource == Source::Day ? "Done" : "Done today")
                                                         : PlanText::purpose(kind);
            uint32_t purposeColor = t.status == Info::Done ? Color::GREEN : Color::GRAY;
            // An earlier day of this week (3 December 2026): missed, moved, or "R1: do it today".
            // A later day: "R1: swap with today" (or "do it today" on a rest day).
            const bool pastDay = mSource == Source::Day && (t.missed != 0 || t.movedTo != 0 || t.movable != 0);
            if (pastDay) {
                purpose = pastLine(t, txt[5], sizeof(txt[5]));
                purposeColor = t.movable == 2 ? Color::GRAY : t.movedTo != 0 ? Color::TEAL : Color::ORANGE_DARK;
            }
            if (mSource == Source::Today && t.notice == Info::NotAllowed && t.why != 0) {
                purpose = ReviewText::easeDenied(t.why);   // TP8: why holding the plan was not allowed
                purposeColor = Color::YELLOW;
            }
            const lv_font_t* nameFont = Theme::font(F::SemiBold20);
            const lv_font_t* whatFont = Theme::font(F::Medium18);
            const bool splitName = WorkoutUi::textWidth(t.name, nameFont) > 170 && splitAtComma(t.name, 1, 2);
            const bool splitWhat = WorkoutUi::textWidth(t.what, whatFont) > 170 && splitAtComma(t.what, 3, 4);
            for (int variant = 0; variant < 3; ++variant) {
                n = 0;
                if (splitName) {
                    add(txt[1], F::SemiBold25, F::SemiBold20, Color::WHITE);
                    add(txt[2], F::SemiBold25, F::SemiBold20, Color::WHITE);
                } else {
                    add(t.name, F::SemiBold25, F::SemiBold20, Color::WHITE);
                }
                if (variant == 0 || t.status == Info::Done || pastDay) {
                    add(purpose, F::Italic18, F::Italic18, purposeColor);
                }
                if (splitWhat) {
                    add(txt[3], F::Medium25, F::Medium18, Color::TEAL);
                    add(txt[4], F::Medium18, F::Regular16, Color::TEAL);
                } else {
                    add(t.what, F::Medium25, F::Medium18, Color::TEAL);
                }
                add(t.target, F::Medium18, F::Regular16, Color::WHITE);
                if (variant < 2) {
                    add(txt[0], F::Italic18, F::Italic18, Color::GRAY);
                }
                if (mStack.set(lines, n)) {
                    break;
                }
            }
            n = 0;   // set above
        } break;
        case Info::RestDay:
            week(0);
            add("Rest day", F::SemiBold25, F::SemiBold20, Color::WHITE);
            add(PlanText::purpose(Kind::Rest), F::Italic18, F::Italic18, Color::GRAY);
            next(1);
            break;
        case Info::BeforeStart:
            add(t.name, F::SemiBold25, F::SemiBold20, Color::WHITE);   // "Plan starts"
            add(t.what, F::Medium25, F::Medium18, Color::TEAL);        // "Mon 16 Nov"
            next(1);
            break;
        case Info::Finished:
            add("Plan complete", F::SemiBold25, F::SemiBold20, Color::WHITE);
            add("Well done", F::Italic18, F::Italic18, Color::TEAL);
            addWrapped("Choose a new plan in the UNA app", 1, 2, Color::GRAY);
            break;
        case Info::PhoneAsks:
            add("New plan", F::SemiBold25, F::SemiBold20, Color::WHITE);
            add("from your phone", F::Medium18, F::Regular16, Color::WHITE);
            add(t.what, F::Medium18, F::Regular16, Color::CYAN);           // "Half marathon, level 2"
            add("Start it?", F::Italic18, F::Italic18, Color::GRAY);
            break;
        case Info::Skipped:  // TP5: today's session was skipped
            week(0);
            add("Skipped", F::SemiBold25, F::SemiBold20, Color::WHITE);
            add(t.name, F::Medium18, F::Regular16, Color::GRAY);
            if (mSource == Source::Day && (t.movedTo != 0 || t.movable != 0)) {
                add(pastLine(t, txt[5], sizeof(txt[5])), F::Italic18, F::Italic18,
                    t.movedTo != 0 ? Color::TEAL : Color::ORANGE_DARK);
            }
            next(1);
            break;
        case Info::Paused:   // TP5: the plan is paused; R1 resumes it
            add("Plan paused", F::SemiBold25, F::SemiBold20, Color::WHITE);
            add(t.what, F::Medium18, F::Regular16, Color::TEAL);           // "since Tue 12 Jan"
            add("Nothing is missed", F::Italic18, F::Italic18, Color::GRAY);
            add("R1: resume it", F::Medium18, F::Regular16, Color::WHITE);
            break;
        case Info::Offer:    // TP5: a missed session offered in place of today's
            if (t.detail >= Info::EaseTired) {
                // TP8: three sessions in a row too slow: hold the plan, by how the runner felt on them
                add("Hold the plan?", F::SemiBold25, F::SemiBold20, Color::WHITE);
                add(t.what, F::Medium18, F::Regular16, Color::TEAL);        // "3 sessions too slow"
                if (t.detail != Info::EaseMixed) {
                    add(t.detail == Info::EaseTired ? "and you were tired" : "though you felt fresh",
                        F::Italic18, F::Italic18, Color::GRAY);
                }
                add("Run this week again?", F::Medium18, F::Regular16, Color::WHITE);
                add("R1 to answer", F::Italic18, F::Italic18, Color::GRAY);
                break;
            }
            if (WorkoutUi::textWidth(t.name, Theme::font(F::SemiBold20)) > 170 && splitAtComma(t.name, 1, 2)) {
                add(txt[1], F::SemiBold25, F::SemiBold20, Color::WHITE);   // "Long run" / "fast finish"
                add(txt[2], F::SemiBold25, F::SemiBold20, Color::WHITE);
            } else {
                add(t.name, F::SemiBold25, F::SemiBold20, Color::WHITE);
            }
            snprintf(txt[0], sizeof(txt[0]), "missed %s", t.what);          // "missed Sun 17 Jan"
            add(txt[0], F::Italic18, F::Italic18, Color::TEAL);
            if (t.detail == Info::LongRun) {
                add("Do it today?", F::Medium25, F::Medium18, Color::WHITE);
            } else {
                add("Do it instead of", F::Medium18, F::Regular16, Color::WHITE);
                add("today's session?", F::Medium18, F::Regular16, Color::WHITE);
            }
            add("R1 to answer", F::Italic18, F::Italic18, Color::GRAY);
            break;
        case Info::PaceAsk:  // TP5: a time trial's 5K waits for "update your paces?"
            add("5K trial", F::SemiBold25, F::SemiBold20, Color::WHITE);
            snprintf(txt[0], sizeof(txt[0]), "%u:%02u", static_cast<unsigned>(t.plannedSec / 60),
                     static_cast<unsigned>(t.plannedSec % 60));
            add(txt[0], F::SemiBold35, F::SemiBold30, Color::TEAL);
            snprintf(txt[1], sizeof(txt[1]), "Paces from %u:%02u", static_cast<unsigned>(t.plannedM / 60),
                     static_cast<unsigned>(t.plannedM % 60));
            add(txt[1], F::Medium18, F::Regular16, Color::WHITE);
            add(t.detail == Info::Jump ? "A big jump?" : "Update them?", F::Italic18, F::Italic18, Color::GRAY);
            break;
        case Info::Problem:
            add("Check your plan", F::SemiBold25, F::SemiBold20, Color::WHITE);
            addWrapped(t.name, 1, 2, Color::YELLOW);
            break;
        case Info::NoPlan:
        default:
            add("No plan", F::SemiBold25, F::SemiBold20, Color::WHITE);
            addWrapped("Choose one in the UNA app", 1, 2, Color::GRAY);
            break;
    }
    if (n > 0 || (t.status != Info::Session && t.status != Info::Done)) {
        mStack.set(lines, n);
    }
    mStack.setVisible(mFirstPage);
    // The title: the week, on a day of the plan with a session; a day of the week, its date.
    if (mSource == Source::Day && t.date != 0) {
        char day[20];
        TimeText::dayDate(t.date, day, sizeof(day));
        for (char* c = day; *c != '\0'; ++c) {
            *c = (*c >= 'a' && *c <= 'z') ? static_cast<char>(*c - 'a' + 'A') : *c;
        }
        snprintf(mTodayTitle, sizeof(mTodayTitle), "%s", day);
    } else if (mSource == Source::Today && t.notice != Info::NoNotice) {
        // TP5: how the last change went, in the title (it is the answer to the action)
        snprintf(mTodayTitle, sizeof(mTodayTitle), "%s", t.notice == Info::Moved ? "CHANGED"
                                                         : t.notice == Info::NotAllowed ? "NOT ALLOWED" : "NO SESSION");
    } else if (t.weeks != 0 && t.repeatOf != 0 && (t.status == Info::Session || t.status == Info::Done)) {
        // TP8: this week runs a plan week again (a missed week repeated, or the plan held); Plan says which week it is
        snprintf(mTodayTitle, sizeof(mTodayTitle), "REPEAT WEEK");
    } else if (t.weeks != 0 && (t.status == Info::Session || t.status == Info::Done)) {
        snprintf(mTodayTitle, sizeof(mTodayTitle), "WEEK %u OF %u", static_cast<unsigned>(t.runWeek + 1),
                 static_cast<unsigned>(t.weeks));
    } else {
        snprintf(mTodayTitle, sizeof(mTodayTitle), "TODAY");
    }
    if (mFirstPage) {
        mTitle->setText(mTodayTitle);
    }

    const bool startable = todayStartable() || t.status == Info::PhoneAsks
                        || (mSource == Source::Day && t.movable != 0)
                        || (mSource == Source::Today && (t.status == Info::Offer || t.status == Info::PaceAsk
                                                         || t.status == Info::Paused));
    mButtons->setR1(startable ? Widgets::Buttons::AMBER : Widgets::Buttons::NONE);
    if (t.status == Info::Session || t.status == Info::Done) {
        mModel.requestPlanDay(t.date);   // the steps, a scroll away
    } else {
        setProgram(nullptr);
    }
}
