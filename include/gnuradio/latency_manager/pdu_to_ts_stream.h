/* -*- c++ -*- */
/*
 * Copyright 2026 Jan Hrebec.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef INCLUDED_LATENCY_MANAGER_PDU_TO_TS_STREAM_H
#define INCLUDED_LATENCY_MANAGER_PDU_TO_TS_STREAM_H

#include <gnuradio/block.h>
#include <gnuradio/latency_manager/api.h>

namespace gr {
namespace latency_manager {

/*!
 * \brief <+description of block+>
 * \ingroup latency_manager
 *
 */
class LATENCY_MANAGER_API pdu_to_ts_stream : virtual public gr::block
{
public:
    typedef std::shared_ptr<pdu_to_ts_stream> sptr;

    /*!
     * \brief Return a shared_ptr to a new instance of latency_manager::pdu_to_ts_stream.
     *
     * To avoid accidental use of raw pointers, latency_manager::pdu_to_ts_stream's
     * constructor is in a private implementation
     * class. latency_manager::pdu_to_ts_stream::make is the public interface for
     * creating new instances.
     */
    static sptr make(uint32_t max_queue_size);


    /**
     * Set Max Queue size
     *
     * @param size - maximum number of queued bursts
     */
    virtual void set_max_queue_size(uint32_t size) = 0;
};

} // namespace latency_manager
} // namespace gr

#endif /* INCLUDED_LATENCY_MANAGER_PDU_TO_TS_STREAM_H */
