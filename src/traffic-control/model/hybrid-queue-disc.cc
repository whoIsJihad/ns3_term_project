#include "hybrid-queue-disc.h"
#include "ns3/log.h"
#include "ns3/uinteger.h"
#include "ns3/double.h"
#include "ns3/drop-tail-queue.h"
#include "ns3/random-variable-stream.h"

namespace ns3 {

NS_LOG_COMPONENT_DEFINE("HybridQueueDisc");

NS_OBJECT_ENSURE_REGISTERED(HybridQueueDisc);

TypeId
HybridQueueDisc::GetTypeId()
{
  static TypeId tid =
    TypeId("ns3::HybridQueueDisc")
      .SetParent<QueueDisc>()
      .SetGroupName("TrafficControl")
      .AddConstructor<HybridQueueDisc>()
      .AddAttribute("TargetDelay",
                    "Desired upper bound for queueing delay",
                    TimeValue(MilliSeconds(5)),
                    MakeTimeAccessor(&HybridQueueDisc::m_targetDelay),
                    MakeTimeChecker())
      .AddAttribute("MaxDelay",
                    "Safety threshold above which drops become aggressive",
                    TimeValue(MilliSeconds(20)),
                    MakeTimeAccessor(&HybridQueueDisc::m_maxDelay),
                    MakeTimeChecker())
      .AddAttribute("Kp",
                    "Proportional gain for control law",
                    DoubleValue(0.5),
                    MakeDoubleAccessor(&HybridQueueDisc::m_kp),
                    MakeDoubleChecker<double>())
      .AddAttribute("Ki",
                    "Integral gain for control law",
                    DoubleValue(0.1),
                    MakeDoubleAccessor(&HybridQueueDisc::m_ki),
                    MakeDoubleChecker<double>())
      .AddAttribute("UpdateInterval",
                    "How often to reset integral error and min delay",
                    TimeValue(MilliSeconds(10)),
                    MakeTimeAccessor(&HybridQueueDisc::m_updateInterval),
                    MakeTimeChecker())
      .AddAttribute("ObservationWindow",
                    "Window for measuring minimum delay",
                    TimeValue(MilliSeconds(100)),
                    MakeTimeAccessor(&HybridQueueDisc::m_observationWindow),
                    MakeTimeChecker())
      .AddTraceSource("DropProbability",
                      "Current drop probability",
                      MakeTraceSourceAccessor(&HybridQueueDisc::m_currentDropProb),
                      "ns3::TracedValueCallback::Double")
      ;
  return tid;
}

HybridQueueDisc::HybridQueueDisc()
  : QueueDisc(QueueDiscSizePolicy::SINGLE_INTERNAL_QUEUE),
    m_targetDelay(MilliSeconds(5)),
    m_maxDelay(MilliSeconds(20)),
    m_kp(0.5),
    m_ki(0.1),
    m_updateInterval(MilliSeconds(10)),
    m_observationWindow(MilliSeconds(100)),
    m_currentDropProb(0.0),
    m_integralError(0.0),
    m_lastUpdate(Seconds(0)),
    m_lastResetTime(Seconds(0)),
    m_minQueueDelay(Time::Max())
{
  NS_LOG_FUNCTION(this);
  m_rand = CreateObject<UniformRandomVariable> ();
}

HybridQueueDisc::~HybridQueueDisc()
{
  NS_LOG_FUNCTION(this);
}

void
HybridQueueDisc::UpdateDropProbability(Time queueDelay)
{
  Time now = Simulator::Now();

  // --- CoDel-inspired: Track minimum delay in observation window ---
  // The minimum delay reveals persistent congestion (not just transient spikes)
  if (queueDelay < m_minQueueDelay)
    {
      m_minQueueDelay = queueDelay;
    }

  // --- PIE-inspired: Rate-limit PI updates to avoid oscillations ---
  if (now - m_lastUpdate < m_updateInterval)
    {
      return; // Skip update, too soon
    }
  m_lastUpdate = now;

  // --- CoDel-inspired: Use MINIMUM delay for error calculation ---
  // If even the minimum delay exceeds target, we have real congestion
  double minDelayUs = m_minQueueDelay.GetMicroSeconds();
  double currentDelayUs = queueDelay.GetMicroSeconds();
  double targetUs = m_targetDelay.GetMicroSeconds();
  
  // Use min delay if valid, otherwise use current delay
  double delayUs = (m_minQueueDelay < Time::Max()) ? minDelayUs : currentDelayUs;
  double error = delayUs - targetUs;

  // --- PIE-inspired: Anti-windup for integral term ---
  if (std::abs(error) < 100.0) // Within 0.1ms of target = stable
    {
      m_integralError = 0.0; // Reset integral when stable
    }
  else
    {
      m_integralError += error;
      // Clamp integral to prevent runaway accumulation
      double maxIntegral = 50000.0;
      if (m_integralError > maxIntegral) m_integralError = maxIntegral;
      if (m_integralError < -maxIntegral) m_integralError = -maxIntegral;
    }

  // --- PIE: PI control law ---
  double control = m_kp * error + m_ki * m_integralError;
  double newProb = m_currentDropProb + control / 1000000.0;
  
  // --- RED-inspired: Clamp probability to valid range ---
  if (newProb < 0.0) newProb = 0.0;
  if (newProb > 0.99) newProb = 0.99;
  m_currentDropProb = newProb;

  // --- Safety mode: Aggressive drop if current delay is critical ---
  if (currentDelayUs > m_maxDelay.GetMicroSeconds())
    {
      m_currentDropProb = 0.5; // Emergency brake
    }

  // --- CoDel-inspired: Periodic reset of observation window ---
  // Fresh start allows adaptation to changing network conditions
  if (now - m_lastResetTime > m_observationWindow)
    {
      m_minQueueDelay = Time::Max(); // Reset min delay tracker
      m_integralError = 0.0;         // Reset integral for fresh window
      m_lastResetTime = now;
    }
}

bool
HybridQueueDisc::DoEnqueue(Ptr<QueueDiscItem> item)
{
  NS_LOG_FUNCTION(this << item);

  // stamp arrival
  item->SetTimeStamp(Simulator::Now());

  // compute estimated queueing delay for this packet (delay of head)
  Time queueDelay = Seconds(0);
  Ptr<QueueDiscItem> front = GetInternalQueue(0)->Peek();
  if (front)
    {
      queueDelay = Simulator::Now() - front->GetTimeStamp();
    }

  UpdateDropProbability(queueDelay);

  double rnd = m_rand->GetValue();
  if (rnd < m_currentDropProb)
    {
      DropBeforeEnqueue(item, OVERLIMIT_DROP); // use generic drop reason
      return false;
    }

  if (GetCurrentSize() + item > GetMaxSize())
    {
      DropBeforeEnqueue(item, OVERLIMIT_DROP);
      return false;
    }

  return GetInternalQueue(0)->Enqueue(item);
}

Ptr<QueueDiscItem>
HybridQueueDisc::DoDequeue(void)
{
  NS_LOG_FUNCTION(this);
  Ptr<QueueDiscItem> item = GetInternalQueue(0)->Dequeue();
  if (!item)
    {
      return nullptr;
    }
  // nothing special on departure for now
  return item;
}

} // namespace ns3
