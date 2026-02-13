/* -*- c++ -*- */
/*
 * Copyright 2026 Jan Hrebec.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "pdu_to_ts_stream_impl.h"
#include <gnuradio/io_signature.h>
#include <gnuradio/pdu.h>

#include <chrono>
#include <thread>

namespace gr {
namespace latency_manager {

static constexpr size_t TS_LEN = 188;

static const uint8_t NULL_TS[TS_LEN] = {
    0x47,
    0x1F,
    0xFF,
    0x10,
    // remaining bytes = 0xFF
};

using output_type = uint8_t;
pdu_to_ts_stream::sptr pdu_to_ts_stream::make(uint32_t max_queue_size)
{
    return gnuradio::make_block_sptr<pdu_to_ts_stream_impl>(max_queue_size);
}


/*
 * The private constructor
 */
pdu_to_ts_stream_impl::pdu_to_ts_stream_impl(uint32_t max_queue_size)
    : gr::block("pdu_to_ts_stream",
                gr::io_signature::make(
                    0 /* min inputs */, 0 /* max inputs */, 0 /* sizeof input item */),
                gr::io_signature::make(
                    1 /* min outputs */, 1 /*max outputs */, sizeof(output_type))),
      d_max_queue_size(max_queue_size)
{
    this->message_port_register_in(msgport_names::pdus());
    this->set_msg_handler(msgport_names::pdus(),
                          [this](pmt::pmt_t msg) { this->store_pdu(msg); });
}

/*
 * Our virtual destructor.
 */
pdu_to_ts_stream_impl::~pdu_to_ts_stream_impl() {}


/*
 * function validates PDUs and stores them in a queue for further processing
 */
void pdu_to_ts_stream_impl::store_pdu(pmt::pmt_t pdu)
{

    // make sure PDU data is formed properly
    if (!(pmt::is_pdu(pdu))) {
        this->d_logger->error("PMT is not a PDU, dropping");
        return;
    }

    pmt::pmt_t meta = pmt::car(pdu);
    pmt::pmt_t v_data = pmt::cdr(pdu);

    if (pmt::length(v_data) != 0) {
        if (pmt::length(v_data) % TS_LEN != 0) {
            this->d_logger->error(
                "PDU received has incorrect length ({:d} not a multiple of {:d})",
                pmt::length(v_data),
                TS_LEN);
            return;
        }
        size_t v_itemsize = pmt::uniform_vector_itemsize(v_data);
        if (v_itemsize != 1) {
            this->d_logger->error(
                "PDU received has incorrect itemsize ({:d} != {:d})", v_itemsize, 1);
            return;
        }

        // pdu data is valid and nonzero length, queue it
        if (d_pdu_queue.size() < d_max_queue_size) {
            d_pdu_queue.push_back(pdu);
            d_drop_ctr = 0;
        } else {
            d_drop_ctr++;
            this->d_logger->warn("Queue full, PDU dropped ({:d} dropped so far)",
                                 d_drop_ctr);
        }
    } else {
        this->d_logger->warn("zero size PDU ignored");
    }

    return;
}

/*
 * this function will pop PDUs off the queue and store the data, returns
 * the number of data elements queued
 */
uint32_t pdu_to_ts_stream_impl::queue_data()
{
    uint32_t data_size = 0;
    // this should only get called when there is data in the queue, but check
    // anyway and return if it is empty
    if (d_pdu_queue.empty()) {
        return data_size;
    }

    pmt::pmt_t pdu = d_pdu_queue.front();
    d_pdu_queue.pop_front();

    // only validated PDUs allowed into queue, validation not required here
    pmt::pmt_t meta = pmt::car(pdu);
    pmt::pmt_t v_data = pmt::cdr(pdu);

    // retrieve the data
    size_t nbytes = 0;
    size_t nitems = 0;
    const output_type* d_in =
        static_cast<const output_type*>(pmt::uniform_vector_elements(v_data, nbytes));
    nitems = nbytes / sizeof(output_type);

    // resize vector once and push elements onto back
    d_data.reserve(d_data.size() + nitems);
    for (size_t i = 0; i < nitems; ++i) {
        d_data.push_back(d_in[i]);
    }
    data_size += (uint32_t)nitems;

    // check if there are future PDUs queued that are untimed and queue them also
    bool done = false;
    while (!done) {
        if (d_pdu_queue.empty()) {
            done = true;
            break;
        }
        pmt::pmt_t pdu2 = d_pdu_queue.front();
        pmt::pmt_t meta2 = pmt::car(pdu2);
        if (pmt::dict_has_key(meta2, metadata_keys::tx_time())) {
            // the next PDU is timed, so we will handle that on the next call
            done = true;
        } else {
            d_pdu_queue.pop_front();
            v_data = pmt::cdr(pdu2);

            // retrieve elements
            d_in = static_cast<const output_type*>(
                pmt::uniform_vector_elements(v_data, nbytes));
            nitems = nbytes / sizeof(output_type);

            // resize vector once and push elements onto back
            d_data.reserve(d_data.size() + nitems);
            for (size_t i = 0; i < nitems; ++i) {
                d_data.push_back(d_in[i]);
            }
            data_size += (uint32_t)nitems;
        }
    }

    // d_tag_sob = true;

    // // if the burst is timed, calculate the time tag
    // pmt::pmt_t pmt_time = pmt::dict_ref(meta, metadata_keys::tx_time(), pmt::PMT_NIL);
    // if (pmt::is_tuple(pmt_time) && pmt::length(pmt_time) >= 2 &&
    //     pmt::is_uint64(pmt::tuple_ref(pmt_time, 0)) &&
    //     pmt::is_real(pmt::tuple_ref(pmt_time, 1))) {
    //     // it's a good tuple...
    //     d_time_tag = pmt_time;
    // }

    // // possibly is a pair
    // if (pmt::is_pair(pmt_time) && pmt::is_uint64(pmt::car(pmt_time)) &&
    //     pmt::is_real(pmt::cdr(pmt_time))) {
    //     // it's a good pair...
    //     d_time_tag = pmt::make_tuple(pmt::car(pmt_time), pmt::cdr(pmt_time));
    // }

    return data_size;
}

void pdu_to_ts_stream_impl::forecast(int noutput_items,
                                     gr_vector_int& ninput_items_required)
{
    ninput_items_required[0] = 0;
}

int pdu_to_ts_stream_impl::general_work(int noutput_items,
                                        gr_vector_int& ninput_items,
                                        gr_vector_const_void_star& input_items,
                                        gr_vector_void_star& output_items)
{
    output_type* out = (output_type*)output_items[0];

    uint32_t produced = 0;
    int data_remaining = d_data.size();

    // if there are no data in the queue, see if more PDUs are ready
    if (data_remaining == 0) {
        // fetch another PDU of data and update the size of the data
        data_remaining = queue_data();

        if (d_pdu_queue.empty() || data_remaining == 0) {
            // // if we have nothing to do, sleep for a short duration to prevent rapid
            // // successive calls and then return zero items
            // std::this_thread::sleep_for(std::chrono::microseconds(25));
            // return 0; /* end if data_remaining == 0 */

            // if we have nothing to do, produce null TS packets
            if ((size_t)noutput_items >= TS_LEN) {
                this->d_logger->warn(
                    "Not enough data to produce a full TS packet, producing null TS");
                memcpy(out, NULL_TS, TS_LEN);
                return TS_LEN;
            } else {
                this->d_logger->warn("Too little space to produce a full null TS packet, "
                                     "producing nothing");
                // not enough space to produce a full null TS, so produce nothing
                std::this_thread::sleep_for(std::chrono::microseconds(25));
                return 0;
            }
        }
    }

    // if everything remaining will fit, send it and tag EOB
    if (data_remaining <= noutput_items) {
        memcpy(out, &d_data[0], data_remaining);
        d_data.clear();
        produced = data_remaining;

        // not everything will fit... send first noutput_items from PDU
    } else {
        if (noutput_items) {
            memcpy(out, &d_data[0], noutput_items);
            d_data.erase(d_data.begin(), d_data.begin() + noutput_items);
            produced = noutput_items;
        }
    }

    // Tell runtime system how many output items we produced.
    return produced;
}

} /* namespace latency_manager */
} /* namespace gr */
