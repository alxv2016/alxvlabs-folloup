// DESIGN.md's kit as LVGL objects, built from ui's fonts and styles and design_tokens' values, as the agent deck's
// widgets component is built from its theme (below, where the kit comes from). Three shapes, so a caller knows what it
// gets from the signature:
//
//   lv_obj_t *MakeX(parent, …)          a styled stock widget; drive it with the plain LVGL API.
//   X MakeX(…) + UpdateX / SetX(const X &, …)   a composite; keep the struct.
//
// Every control joins lvgl_display::Group(): UP and DOWN walk the focus, OK clicks, and a focused control's ring is
// outside it. An editable control — the range slider, a roller, a text view being read — opens on OK, takes UP and DOWN as its own while open, and closes on OK. Nothing
// moves: a change lands in one refresh (DESIGN → Motion). Call ui::Start() first, and everything under
// lvgl_display::Lock(). This header declares nothing; include the widget's own header where one is needed.
//
// Where the kit comes from. The agent deck is the author's other firmware, a 480 × 320 landscape status panel for
// coding agents on a 166 ppi glass; its source is the separate `claude-agent-deck-3` repository, which this repo does
// not hold: `components/widgets/` (each widget's code), `components/theme/` (its tokens) and `components/icons/source/`
// (the art), read on 2026-11-20. BYTE-90 is the separate `byte90-series3` repository: `components/ui_widgets/`,
// `ui_router`, `ui_sheet`, `ui_dialog`, `ui_toast`, `ui_keyboard`, `ui_icons` and `ui_haptics` for the network row, the
// dialog, the dropdown, the horizontal pager, the carousel, the keyboard and the text input, and `assets/icons` for the
// glyphs (marks/make_marks.py). DESIGN.md wins for every rule, token and look; the repos are provenance only.
//
// How a deck widget is ported: by its shapes, proportions and layout, never redrawn. The deck's px × 1.416 (235 / 166,
// the Sticky's ppi over the deck's), rounded to a token; its tones mapped to black, white and the light dither in the
// order of their strength; its motion left out. Each widget's .cpp gives its deck figures, as the deck's source reads
// them, beside the scaled ones and FolloUp's. The deck's one base radius, 10, is `rounded.lg` 12 everywhere it appears
// (buttons, chips, rows, cards, a text view's ring, a range slider's track); its small radius 5, a checkbox's mark, is
// `rounded.md` 8; its pills (the toggle, the progress and step pieces, the scroll indicator's, the page dots, the radio
// mark) are `rounded.full`. Its type sizes, 16, 18 and 22, times 1.416 are 22.7, 25.5 and 31.2 px, and take the scale's
// nearest: `caption` 26, `caption` 26 and `label` 30 (the scale starts at 26 and has no 20 or 25). The deck calls them
// `label_xs` and `label_sm`; its medium and bold are weights 600 and 700.

#pragma once

#include "widgets/art.h"               // Logo, Illustration, MakeLogo, MakeIllustration, LogoSize, IllustrationSize
#include "widgets/banner.h"            // MakeBanner, SetBannerWords
#include "widgets/button.h"            // MakeButton, ButtonVariant
#include "widgets/carousel.h"          // Carousel, CarouselCard, MakeCarousel, CarouselIndex, ShowCarouselCard
#include "widgets/checkbox.h"          // MakeCheckbox, MakeCheckMark, SetCheckMark
#include "widgets/checkbox_row.h"      // CheckboxRow, MakeCheckboxRow, SetCheckboxRowEnabled
#include "widgets/chip.h"              // MakeChip
#include "widgets/choice_card.h"       // MakeChoiceCard, SetChoiceChosen, ChoiceChosen
#include "widgets/detail_row.h"        // DetailRow, MakeDetailRow, SetDetailRow
#include "widgets/count_badge.h"      // MakeCountBadge, SetCountBadge
#include "widgets/dialog.h"            // Dialog, MakeDialog, OpenDialog, CloseDialog
#include "widgets/dropdown.h"          // Dropdown, MakeDropdown, DropdownSelected, SetDropdownSelected, ChooseDropdown, SetDropdownEnabled, SetDropdownOpener
#include "widgets/glyph.h"             // Glyph, IconAction
#include "widgets/horizontal_pager.h"  // HorizontalPager, MakeHorizontalPager, UpdateHorizontalPager, HorizontalPagerPage, HorizontalPagerPages
#include "widgets/icon_button.h"        // MakeIconButton, IconButtonWords
#include "widgets/keyboard.h"          // KeyboardKind, KeyboardConfig, OpenKeyboard
#include "widgets/layout.h"          // MakePlain, MakePlaced, SideMargin, StackSpec, MakeStack, TitleSpot, TitleX, TitleY, MakePageTitle, CardSurface, MakeCardSurface, MakeEmptyBlock, SetEmptyBlockWords, EmptyBlockWords
#include "widgets/list_view.h"         // ListView, PageWords, Make/UpdateListView, ListViewPage(s), ListViewSpare
#include "widgets/list_row.h"          // MakeListRow, MakeListRowShell, SetListRowChosen
#include "widgets/menu_list.h"        // MakeMenuList, AddMenuRow, SetMenuRowCount
#include "widgets/nav_footer.h"       // NavItem, MicState, MakeNavFooter, SetNavFooterMic
#include "widgets/network_row.h"       // NetworkState, MakeNetworkRow, SetNetworkRow
#include "widgets/page_dots.h"         // MakePageDots, SetPageDot
#include "widgets/progress_bar.h"      // ProgressBar, MakeProgressBar, SetProgress
#include "widgets/radio.h"             // MakeRadio
#include "widgets/radio_button_row.h"  // RadioButtonRow, MakeRadioButtonRow, ChooseRadioButtonRow, SetRadioButtonRowEnabled
#include "widgets/radio_row.h"         // MakeRadioRow, SetRadioChosen, RadioChosen
#include "widgets/range_slider.h"      // RangeSlider, MakeRangeSlider, RangeSliderValue, SetRangeSliderValue, SetRangeSliderEnabled
#include "widgets/roller.h"            // Roller, RollerSpec, MakeRoller, MakeNumberRoller, RollerSelected, RollerValue, SetRoller, SetRollerValue, SetRollerCount, RollerCount, RollerOpen
#include "widgets/scroll_indicator.h"  // ScrollIndicator, MakeScrollIndicator, UpdateScrollIndicator
#include "widgets/section_heading.h"   // MakeSectionHeading
#include "widgets/section_view.h"      // SectionView, MakeSectionView, MakeSection, UpdateSectionView, SectionViewSpare
#include "widgets/select_sheet.h"      // OpenSelectSheet, OpenActionsSheet, ActionsSheet, CloseSelectSheet, SelectSheetOpen, SelectSheetRowsPerPage
#include "widgets/segment.h"           // MakeSegment, SegmentChosen, SetSegmentChosen, SetSegmentEnabled
#include "widgets/status_bar.h"        // DeviceStatus, WifiState, MakeStatusBar, MakeStatusRow, SetStatusBar
#include "widgets/status_block.h"      // MakeStatusBlock, StatusMark
#include "widgets/status_line.h"       // MakeStatusLine
#include "widgets/step_bar.h"          // StepBar, StepState, MakeStepBar, SetStep
#include "widgets/text_input.h"        // TextInput, MakeTextInput, MakePasswordInput, InputText, SetInputText, InputAppend, InputErase, SetInputShown, SetInputEnabled, SetInputActivateHandler, InputKeyboardTarget
#include "widgets/text_view.h"         // TextView, TextViewSpec, TextRole, MakeTextView, SetTextView, TextViewPage, TextViewPages
#include "widgets/tag.h"               // MakeTag, SetTag, TagWidth
#include "widgets/record_line.h"       // RecordLine, RecordLineItem, RecordLineLook, MakeRecordLine, SetRecordLine, RecordLineDigitsCentre2
#include "widgets/empty_state.h"       // MakeEmptyState, SetEmptyStateWords
#include "widgets/timeline.h"          // Timeline, TimelineItem, TimelineDay, TimelineConfig, MakeTimeline, SetTimeline, SetTimelineChecked, SetTimelineOpener, TimelineRow, TimelineRows, TimelinePage, TimelinePages
#include "widgets/toggle.h"            // MakeToggle
#include "widgets/toggle_icon_button.h" // MakeToggleIconButton
#include "widgets/toggle_icon_row.h"   // ToggleIconRow, MakeToggleIconRow, SetToggleIconRowEnabled
#include "widgets/toggle_row.h"        // ToggleRow, MakeToggleRow, SetToggleRowEnabled
#include "widgets/value_row.h"         // ValueRow, MakeValueRow, SetValueRow
