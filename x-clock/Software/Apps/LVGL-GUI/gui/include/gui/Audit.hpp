/**
 ******************************************************************************
 * @file    Audit.hpp
 * @brief   The text-fit audit (simulator only): every row of text the face can show, in its worst case,
 *          measured with LVGL and the real brand fonts against the disc and against its neighbours.
 *          Run it with HYBRIDCLOCK_AUDIT=1 (docs/experiments/audit.sh); the exit code is 0 if everything fits.
 ******************************************************************************
 */

#ifndef HYBRID_CLOCK_AUDIT_HPP
#define HYBRID_CLOCK_AUDIT_HPP

#ifdef HYBRIDCLOCK_SIMULATOR
int runTextAudit();
#endif

#endif // HYBRID_CLOCK_AUDIT_HPP
