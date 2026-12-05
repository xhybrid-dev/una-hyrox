/**
 ******************************************************************************
 * @file    AuditDriver.hpp
 * @brief   The simulator's text-fit audit run: hands each screen its worst
 *          case (the longest states, words and durations, 255.0 bpm, every
 *          spell row full), checks every label with Audit::check() and exits
 *          with how many problems there were. Started when the environment
 *          variable XENERGY_AUDIT is set. Compiled to nothing on the watch.
 ******************************************************************************
 */

#ifndef XENERGY_AUDIT_DRIVER_HPP
#define XENERGY_AUDIT_DRIVER_HPP

class Model;

namespace AuditDriver
{
#if defined(SIMULATOR)
/// Start the run if XENERGY_AUDIT is set; does nothing otherwise.
void startIfRequested(Model& model);
#else
inline void startIfRequested(Model&) {}
#endif
} // namespace AuditDriver

#endif // XENERGY_AUDIT_DRIVER_HPP
