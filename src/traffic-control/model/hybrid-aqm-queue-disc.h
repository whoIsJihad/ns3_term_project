/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */
/*
 * Hybrid AQM Queue Discipline
 *
 * Combines the best aspects of four AQM algorithms:
 *   - CoDel : 5 ms delay target (sojourn-time measurement)
 *   - PIE   : PI control law (proportional + integral), no manual tuning
 *   - RED   : probabilistic dropping (fair across flows)
 *   - DropTail : no per-flow state, low overhead
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#ifndef HYBRID_AQM_QUEUE_DISC_H
#define HYBRID_AQM_QUEUE_DISC_H

#include "queue-disc.h"

#include "ns3/event-id.h"
#include "ns3/nstime.h"
#include "ns3/random-variable-stream.h"

#include <deque>

namespace ns3
{

/**
 * \ingroup traffic-control
 *
 * \brief Hybrid AQM queue disc
 *
 * Combines CoDel's sojourn-time delay target, PIE's PI control law,
 * RED's probabilistic dropping, and DropTail's simplicity.
 *
 * On every 10 ms update tick the algorithm measures the sojourn time of
 * the head-of-queue packet and adjusts the drop probability using a
 * proportional-integral (PI) controller:
 *
 *   error          = current_delay_us - target_delay_us
 *   integral_error += error * dt
 *   delta_prob     = (k_p * error + k_i * integral_error) / 1e6
 *   drop_prob      = clamp(drop_prob + delta_prob, 0, 0.99)
 *
 * A packet arriving while drop_prob > 0 is dropped with probability
 * drop_prob before being enqueued (RED-style).
 * If the delay exceeds max_delay, the drop probability is forced to 0.5
 * as a safety valve.
 */
class HybridAqmQueueDisc : public QueueDisc
{
  public:
    /**
     * \brief Get the TypeId.
     * \return the object TypeId
     */
    static TypeId GetTypeId();

    HybridAqmQueueDisc();
    ~HybridAqmQueueDisc() override;

  private:
    // -----------------------------------------------------------------------
    // Configurable parameters (all accessible via NS-3 attribute system)
    // -----------------------------------------------------------------------
    Time m_targetDelay;    //!< Target sojourn delay (default 5 ms, CoDel-inspired)
    Time m_maxDelay;       //!< Safety threshold – force 0.5 drop prob above this (default 20 ms)
    double m_kp;           //!< Proportional gain (default 0.5)
    double m_ki;           //!< Integral gain (default 0.1)
    Time m_updateInterval; //!< Period of the PI update tick (default 10 ms)

    // -----------------------------------------------------------------------
    // Internal state
    // -----------------------------------------------------------------------
    double m_dropProb;       //!< Current drop probability [0, 0.99]
    double m_integralError;  //!< Accumulated integral error term
    Time m_lastUpdateTime;   //!< Timestamp of last update (unused externally)

    std::deque<Time> m_arrivalTimes; //!< Per-packet arrival timestamps (FIFO order)
    Ptr<UniformRandomVariable> m_rng;
    EventId m_updateEvent;

    // -----------------------------------------------------------------------
    // Internal helpers
    // -----------------------------------------------------------------------

    /**
     * \brief Return the sojourn time of the oldest packet in the queue.
     *        Returns Time(0) when the queue is empty.
     */
    Time GetCurrentDelay() const;

    /**
     * \brief PI control update – recalculates m_dropProb and reschedules itself.
     */
    void UpdateDropProbability();

    // -----------------------------------------------------------------------
    // QueueDisc interface overrides
    // -----------------------------------------------------------------------
    bool DoEnqueue(Ptr<QueueDiscItem> item) override;
    Ptr<QueueDiscItem> DoDequeue() override;
    Ptr<const QueueDiscItem> DoPeek() override;
    bool CheckConfig() override;
    void InitializeParams() override;
};

} // namespace ns3

#endif /* HYBRID_AQM_QUEUE_DISC_H */
