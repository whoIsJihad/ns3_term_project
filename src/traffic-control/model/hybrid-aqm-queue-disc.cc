/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */
/*
 * Hybrid AQM Queue Discipline – implementation
 *
 * Combines CoDel delay target + PIE PI-controller + RED probabilistic drop
 * + DropTail simplicity (no per-flow state).
 *
 * SPDX-License-Identifier: GPL-2.0-only
 */

#include "hybrid-aqm-queue-disc.h"

#include "ns3/boolean.h"
#include "ns3/double.h"
#include "ns3/drop-tail-queue.h"
#include "ns3/log.h"
#include "ns3/object-factory.h"
#include "ns3/simulator.h"
#include "ns3/uinteger.h"

#include <cmath>

namespace ns3
{

NS_LOG_COMPONENT_DEFINE("HybridAqmQueueDisc");

NS_OBJECT_ENSURE_REGISTERED(HybridAqmQueueDisc);

TypeId
HybridAqmQueueDisc::GetTypeId()
{
    static TypeId tid =
        TypeId("ns3::HybridAqmQueueDisc")
            .SetParent<QueueDisc>()
            .SetGroupName("TrafficControl")
            .AddConstructor<HybridAqmQueueDisc>()
            // -----------------------------------------------------------------
            // Attributes
            // -----------------------------------------------------------------
            .AddAttribute("MaxSize",
                          "Maximum number of packets accepted by this queue disc",
                          QueueSizeValue(QueueSize("100p")),
                          MakeQueueSizeAccessor(&QueueDisc::SetMaxSize,
                                               &QueueDisc::GetMaxSize),
                          MakeQueueSizeChecker())
            .AddAttribute("TargetDelay",
                          "Target sojourn (queuing) delay – CoDel-inspired (default 5 ms)",
                          TimeValue(MilliSeconds(5)),
                          MakeTimeAccessor(&HybridAqmQueueDisc::m_targetDelay),
                          MakeTimeChecker())
            .AddAttribute("MaxDelay",
                          "Safety threshold: force drop probability to 0.5 above this delay "
                          "(default 20 ms)",
                          TimeValue(MilliSeconds(20)),
                          MakeTimeAccessor(&HybridAqmQueueDisc::m_maxDelay),
                          MakeTimeChecker())
            .AddAttribute("Kp",
                          "Proportional gain of the PI controller (default 0.5)",
                          DoubleValue(0.5),
                          MakeDoubleAccessor(&HybridAqmQueueDisc::m_kp),
                          MakeDoubleChecker<double>(0.0, 10.0))
            .AddAttribute("Ki",
                          "Integral gain of the PI controller (default 0.1)",
                          DoubleValue(0.1),
                          MakeDoubleAccessor(&HybridAqmQueueDisc::m_ki),
                          MakeDoubleChecker<double>(0.0, 10.0))
            .AddAttribute("UpdateInterval",
                          "Period of the drop-probability update tick (default 10 ms)",
                          TimeValue(MilliSeconds(10)),
                          MakeTimeAccessor(&HybridAqmQueueDisc::m_updateInterval),
                          MakeTimeChecker());
    return tid;
}

// ---------------------------------------------------------------------------
// Constructor / Destructor
// ---------------------------------------------------------------------------

HybridAqmQueueDisc::HybridAqmQueueDisc()
    : QueueDisc(QueueDiscSizePolicy::SINGLE_INTERNAL_QUEUE),
      m_targetDelay(MilliSeconds(5)),
      m_maxDelay(MilliSeconds(20)),
      m_kp(0.5),
      m_ki(0.1),
      m_updateInterval(MilliSeconds(10)),
      m_dropProb(0.0),
      m_integralError(0.0),
      m_lastUpdateTime(Time(0))
{
    NS_LOG_FUNCTION(this);
    m_rng = CreateObject<UniformRandomVariable>();
}

HybridAqmQueueDisc::~HybridAqmQueueDisc()
{
    NS_LOG_FUNCTION(this);
}

// ---------------------------------------------------------------------------
// Private helper: sojourn time of the oldest queued packet
// ---------------------------------------------------------------------------

Time
HybridAqmQueueDisc::GetCurrentDelay() const
{
    if (m_arrivalTimes.empty())
    {
        return Time(0);
    }
    Time now = Simulator::Now();
    Time oldest = m_arrivalTimes.front();
    return (now > oldest) ? (now - oldest) : Time(0);
}

// ---------------------------------------------------------------------------
// PI control update (scheduled every m_updateInterval)
// ---------------------------------------------------------------------------

void
HybridAqmQueueDisc::UpdateDropProbability()
{
    NS_LOG_FUNCTION(this);

    Time currentDelay = GetCurrentDelay();
    double delayUs = currentDelay.GetMicroSeconds();
    double targetUs = m_targetDelay.GetMicroSeconds();
    double maxUs = m_maxDelay.GetMicroSeconds();

    uint32_t qLen = GetInternalQueue(0)->GetCurrentSize().GetValue();

    if (qLen == 0)
    {
        // Empty queue – no congestion signal needed
        m_dropProb = 0.0;
        m_integralError = 0.0;
    }
    else if (delayUs > maxUs)
    {
        // Safety valve: delay far above threshold – aggressive drop
        m_dropProb = 0.5;
    }
    else if (delayUs < targetUs)
    {
        // Delay below target – gently relieve drop pressure
        m_dropProb *= 0.95;
        m_integralError *= 0.9; // bleed integral windup
    }
    else
    {
        // Delay above target – PI control law
        double error = delayUs - targetUs;
        m_integralError += error * m_updateInterval.GetSeconds();

        double delta = (m_kp * error + m_ki * m_integralError) / 1.0e6;
        double newProb = m_dropProb + delta;

        // Clamp to [0, 0.99]
        if (newProb < 0.0)
        {
            newProb = 0.0;
        }
        if (newProb > 0.99)
        {
            newProb = 0.99;
        }
        m_dropProb = newProb;
    }

    // Reset integral when delay is essentially at target (within 0.1 ms)
    double errorMs =
        std::fabs(currentDelay.GetMilliSeconds() - m_targetDelay.GetMilliSeconds());
    if (errorMs < 0.1)
    {
        m_integralError = 0.0;
    }

    m_lastUpdateTime = Simulator::Now();

    NS_LOG_DEBUG("HybridAQM update: delay=" << currentDelay.GetMilliSeconds()
                                            << "ms  dropProb=" << m_dropProb);

    // Re-schedule next update
    m_updateEvent = Simulator::Schedule(m_updateInterval,
                                        &HybridAqmQueueDisc::UpdateDropProbability,
                                        this);
}

// ---------------------------------------------------------------------------
// DoEnqueue: probabilistic early drop (RED-style)
// ---------------------------------------------------------------------------

bool
HybridAqmQueueDisc::DoEnqueue(Ptr<QueueDiscItem> item)
{
    NS_LOG_FUNCTION(this << item);

    // Hard limit (overflow)
    if (GetCurrentSize() >= GetMaxSize())
    {
        NS_LOG_DEBUG("HybridAQM: queue overflow – drop");
        DropBeforeEnqueue(item, "Overflow");
        return false;
    }

    // Probabilistic early drop
    if (m_dropProb > 0.0 && m_rng->GetValue() < m_dropProb)
    {
        NS_LOG_DEBUG("HybridAQM: probabilistic drop  prob=" << m_dropProb);
        DropBeforeEnqueue(item, "HybridAQM-Drop");
        return false;
    }

    // Record arrival timestamp for sojourn-time measurement
    m_arrivalTimes.push_back(Simulator::Now());

    bool enqueued = GetInternalQueue(0)->Enqueue(item);
    if (!enqueued)
    {
        m_arrivalTimes.pop_back(); // keep timestamp list in sync
    }
    return enqueued;
}

// ---------------------------------------------------------------------------
// DoDequeue: remove packet and its arrival timestamp
// ---------------------------------------------------------------------------

Ptr<QueueDiscItem>
HybridAqmQueueDisc::DoDequeue()
{
    NS_LOG_FUNCTION(this);

    Ptr<QueueDiscItem> item = GetInternalQueue(0)->Dequeue();
    if (item && !m_arrivalTimes.empty())
    {
        m_arrivalTimes.pop_front();
    }
    return item;
}

// ---------------------------------------------------------------------------
// DoPeek: required by QueueDisc base class
// ---------------------------------------------------------------------------

Ptr<const QueueDiscItem>
HybridAqmQueueDisc::DoPeek()
{
    NS_LOG_FUNCTION(this);
    return GetInternalQueue(0)->Peek();
}

// ---------------------------------------------------------------------------
// CheckConfig: validate / auto-create the single internal queue
// ---------------------------------------------------------------------------

bool
HybridAqmQueueDisc::CheckConfig()
{
    NS_LOG_FUNCTION(this);

    if (GetNQueueDiscClasses() > 0)
    {
        NS_LOG_ERROR("HybridAqmQueueDisc cannot have classes");
        return false;
    }
    if (GetNPacketFilters() > 0)
    {
        NS_LOG_ERROR("HybridAqmQueueDisc cannot have packet filters");
        return false;
    }

    if (GetNInternalQueues() == 0)
    {
        // Auto-create a DropTail queue as sole internal queue
        AddInternalQueue(
            CreateObjectWithAttributes<DropTailQueue<QueueDiscItem>>(
                "MaxSize", QueueSizeValue(GetMaxSize())));
    }

    if (GetNInternalQueues() != 1)
    {
        NS_LOG_ERROR("HybridAqmQueueDisc requires exactly 1 internal queue");
        return false;
    }

    return true;
}

// ---------------------------------------------------------------------------
// InitializeParams: kick off the periodic PI update loop
// ---------------------------------------------------------------------------

void
HybridAqmQueueDisc::InitializeParams()
{
    NS_LOG_FUNCTION(this);
    NS_LOG_INFO("HybridAQM initializing. TargetDelay="
                << m_targetDelay.GetMilliSeconds() << "ms  MaxDelay="
                << m_maxDelay.GetMilliSeconds() << "ms  Kp=" << m_kp
                << "  Ki=" << m_ki << "  UpdateInterval="
                << m_updateInterval.GetMilliSeconds() << "ms");

    m_dropProb = 0.0;
    m_integralError = 0.0;
    m_lastUpdateTime = Simulator::Now();
    m_arrivalTimes.clear();

    m_updateEvent = Simulator::Schedule(m_updateInterval,
                                        &HybridAqmQueueDisc::UpdateDropProbability,
                                        this);
}

} // namespace ns3
