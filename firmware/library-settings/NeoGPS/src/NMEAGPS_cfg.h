#ifndef NMEAGPS_CFG_H
#define NMEAGPS_CFG_H

//  Copyright (C) 2014-2017, SlashDevin
//
//  This file is part of NeoGPS
//
//  NeoGPS is free software: you can redistribute it and/or modify
//  it under the terms of the GNU General Public License as published by
//  the Free Software Foundation, either version 3 of the License, or
//  (at your option) any later version.

// ============================================================
// ALTURA RALLY M9V NMEA-ONLY CONFIG — v1.0.74k-M9V Phase 1.5
// Deploy to: <Arduino libraries>/NeoGPS/src/NMEAGPS_cfg.h
//
// Changes from v1.0.73-M9V:
//   CHANGE F — LAST_SENTENCE_IN_INTERVAL changed from NMEA_RMC to NMEA_GGA.
//
//   Root cause (found via gpsTask raw stream dump in v1.0.74k):
//   At 50 Hz priority navigation mode, the M9V emits sentences in this order:
//     $GNRMC,...,A,V*xx  (RMC with NMEA 4.1 navigation-status field appended)
//     $GNGGA,...*xx      (GGA)
//     $GNRMC,...         (next interval)
//     ...
//   RMC arrives BEFORE GGA in each interval. With LAST_SENTENCE_IN_INTERVAL
//   = NMEA_RMC, the parser fired gps.available() upon seeing RMC — before GGA
//   had arrived. The merged fix had RMC data but the GGA for that interval was
//   orphaned. Additionally, the M9V's NMEA 4.10 extended RMC sentence appends
//   a navigation-status field (e.g. ",V") before the checksum. NeoGPS's RMC
//   parser does not consume this extra field and the sentence may be rejected.
//
//   Fix: Set LAST_SENTENCE_IN_INTERVAL = NMEA_GGA. GGA is always the second
//   sentence of each interval (after RMC). By the time GGA fires, RMC data
//   for the same timestamp has already been accumulated via EXPLICIT_MERGING.
//   The merged fix contains both RMC fields (lat/lon/speed/heading) and GGA
//   fields (altitude/HDOP/satellites). If the extended RMC is silently
//   discarded by the parser, the fix still has position from GGA.
//
// Phase 2 will add UBX sidecar — no NMEAGPS_cfg.h changes needed for that.
// ============================================================

#include "GPSfix_cfg.h"

//------------------------------------------------------
#define NMEAGPS_PARSE_GGA    /* v1.0.73-M9V CHANGE A */
//#define NMEAGPS_PARSE_GLL
//#define NMEAGPS_PARSE_GSA
//#define NMEAGPS_PARSE_GSV
//#define NMEAGPS_PARSE_GST
#define NMEAGPS_PARSE_RMC    /* v1.0.73-M9V CHANGE B */
//#define NMEAGPS_PARSE_VTG
//#define NMEAGPS_PARSE_ZDA

//------------------------------------------------------
// v1.0.74k-M9V CHANGE F — GGA is the last sentence per interval at 50 Hz.
//   The M9V emits RMC first then GGA. Setting GGA as the interval gate
//   ensures RMC data is already merged when gps.available() fires.

#define LAST_SENTENCE_IN_INTERVAL NMEAGPS::NMEA_GGA

//------------------------------------------------------
#define NMEAGPS_EXPLICIT_MERGING
//#define NMEAGPS_IMPLICIT_MERGING

#ifdef NMEAGPS_IMPLICIT_MERGING
  #define NMEAGPS_MERGING NMEAGPS::IMPLICIT_MERGING
  #define NMEAGPS_INIT_FIX(m)
  #define NMEAGPS_INVALIDATE(m) m_fix.valid.m = false
#else
  #ifdef NMEAGPS_EXPLICIT_MERGING
    #define NMEAGPS_MERGING NMEAGPS::EXPLICIT_MERGING
  #else
    #define NMEAGPS_MERGING NMEAGPS::NO_MERGING
    #define NMEAGPS_NO_MERGING
  #endif
  #define NMEAGPS_INIT_FIX(m) m.valid.init()
  #define NMEAGPS_INVALIDATE(m)
#endif

#if ( defined(NMEAGPS_NO_MERGING) + \
    defined(NMEAGPS_IMPLICIT_MERGING) + \
    defined(NMEAGPS_EXPLICIT_MERGING) )  > 1
  #error Only one MERGING technique should be enabled in NMEAGPS_cfg.h!
#endif

//------------------------------------------------------
#define NMEAGPS_FIX_MAX 1

#if defined(NMEAGPS_EXPLICIT_MERGING) && (NMEAGPS_FIX_MAX == 0)
  #error You must define FIX_MAX >= 1 to allow EXPLICIT merging in NMEAGPS_cfg.h
#endif

//------------------------------------------------------
#define NMEAGPS_KEEP_NEWEST_FIXES true

//------------------------------------------------------
//#define NMEAGPS_INTERRUPT_PROCESSING

#ifdef  NMEAGPS_INTERRUPT_PROCESSING
  #define NMEAGPS_PROCESSING_STYLE NMEAGPS::PS_INTERRUPT
#else
  #define NMEAGPS_PROCESSING_STYLE NMEAGPS::PS_POLLING
#endif

//------------------------------------------------------
//#define NMEAGPS_SAVE_TALKER_ID
//#define NMEAGPS_PARSE_TALKER_ID

#define NMEAGPS_PARSE_PROPRIETARY
#ifdef NMEAGPS_PARSE_PROPRIETARY
  //#define NMEAGPS_SAVE_MFR_ID
  #define NMEAGPS_PARSE_MFR_ID   /* v1.0.73-M9V CHANGE E */
#endif

//------------------------------------------------------
//#define NMEAGPS_PARSE_SATELLITES
//#define NMEAGPS_PARSE_SATELLITE_INFO

#ifdef NMEAGPS_PARSE_SATELLITES
  #define NMEAGPS_MAX_SATELLITES (20)
  #ifndef GPS_FIX_SATELLITES
    #error GPS_FIX_SATELLITES must be defined in GPSfix.h!
  #endif
#endif

#if defined(NMEAGPS_PARSE_SATELLITE_INFO) & \
    !defined(NMEAGPS_PARSE_SATELLITES)
  #error NMEAGPS_PARSE_SATELLITES must be defined!
#endif

//------------------------------------------------------
#define NMEAGPS_STATS

//------------------------------------------------------
// v1.0.73-M9V CHANGE D — NMEAGPS_DERIVED_TYPES kept; harmless and gives
//   access to NeoGPS::Location_t which gpsTask() uses for the anchor.

#define NMEAGPS_DERIVED_TYPES

#ifdef NMEAGPS_DERIVED_TYPES
  #define NMEAGPS_VIRTUAL virtual
#else
  #define NMEAGPS_VIRTUAL
#endif

//-----------------------------------
#if (defined(NMEAGPS_PARSE_TALKER_ID) | defined(NMEAGPS_PARSE_MFR_ID)) &  \
           !defined(NMEAGPS_DERIVED_TYPES)
  #error You must define NMEAGPS_DERIVED_TYPES in NMEAGPS.h in order to parse Talker and/or Mfr IDs!
#endif

//------------------------------------------------------
#define NMEAGPS_VALIDATE_CHARS false
#define NMEAGPS_VALIDATE_FIELDS false

//------------------------------------------------------
#define NMEAGPS_COMMA_NEEDED

//------------------------------------------------------
#define NMEAGPS_RECOGNIZE_ALL

//------------------------------------------------------
//#define NMEAGPS_PARSING_SCRATCHPAD

//------------------------------------------------------
//#define NMEAGPS_TIMESTAMP_FROM_INTERVAL
//#define NMEAGPS_TIMESTAMP_FROM_PPS

#if defined( NMEAGPS_TIMESTAMP_FROM_INTERVAL ) &   \
    defined( NMEAGPS_TIMESTAMP_FROM_PPS )
  #error You cannot enable both TIMESTAMP_FROM_INTERVAL and PPS in NMEAGPS_cfg.h!
#endif

#endif
