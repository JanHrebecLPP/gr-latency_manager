/* -*- c++ -*- */
/*
 * Copyright 2026 Jan Hrebec.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef INCLUDED_LATENCY_MANAGER_PDU_TO_TS_STREAM_IMPL_H
#define INCLUDED_LATENCY_MANAGER_PDU_TO_TS_STREAM_IMPL_H

#include <gnuradio/latency_manager/pdu_to_ts_stream.h>

namespace gr {
namespace latency_manager {

class pdu_to_ts_stream_impl : public pdu_to_ts_stream
{
private:
    // Nothing to declare in this block.
    void store_pdu(pmt::pmt_t pdu);
    uint32_t queue_data();
    std::list<pmt::pmt_t> d_pdu_queue;
    uint32_t d_drop_ctr;
    uint32_t d_max_queue_size;
    std::vector<uint8_t> d_data;

public:
    pdu_to_ts_stream_impl(uint32_t max_queue_size);
    ~pdu_to_ts_stream_impl();

    void set_max_queue_size(uint32_t size) override { d_max_queue_size = size; }

    // Where all the action really happens
    void forecast(int noutput_items, gr_vector_int& ninput_items_required);

    int general_work(int noutput_items,
                     gr_vector_int& ninput_items,
                     gr_vector_const_void_star& input_items,
                     gr_vector_void_star& output_items);
};

} // namespace latency_manager
} // namespace gr

#endif /* INCLUDED_LATENCY_MANAGER_PDU_TO_TS_STREAM_IMPL_H */
