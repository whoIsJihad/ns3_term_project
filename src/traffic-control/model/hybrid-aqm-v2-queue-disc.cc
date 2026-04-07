#include "hybrid-aqm-v2-queue-disc.h"
#include "ns3/log.h"
#include "ns3/uinteger.h"
#include "ns3/double.h"
#include "ns3/drop-tail-queue.h"
#include "ns3/random-variable-stream.h"
#include "ns3/simulator.h"
#include "ns3/object-factory.h"

namespace ns3 {

NS_LOG_COMPONENT_DEFINE("HybridAqmV2QueueDisc");

NS_OBJECT_ENSURE_REGISTERED(HybridAqmV2QueueDisc);

TypeId
HybridAqmV2QueueDisc::GetTypeId()
{
  static TypeId tid =
    TypeId("ns3::HybridAqmV2QueueDisc")
      .SetParent<QueueDisc>()
      .SetGroupName("TrafficControl")
      .AddConstructor<HybridAqmV2QueueDisc>()
      .AddAttribute("MaxSize",
            "Hard queue-disc limit in packets/bytes; packets mode uses values like 100p",
            QueueSizeValue(QueueSize("100p")),
            MakeQueueSizeAccessor(&QueueDisc::SetMaxSize,
                  &QueueDisc::GetMaxSize),
            MakeQueueSizeChecker())
      .AddAttribute("TargetDelay",
                    "Desired upper bound for queueing delay",
                    TimeValue(MilliSeconds(5)),
                    MakeTimeAccessor(&HybridAqmV2QueueDisc::m_targetDelay),
                    MakeTimeChecker())
      .AddAttribute("MaxDelay",
                    "Safety threshold above which drops become aggressive",
                    TimeValue(MilliSeconds(20)),
                    MakeTimeAccessor(&HybridAqmV2QueueDisc::m_maxDelay),
                    MakeTimeChecker())
      .AddAttribute("Kp",
                    "Proportional gain for PI control law",
                    DoubleValue(0.5),
                    MakeDoubleAccessor(&HybridAqmV2QueueDisc::m_kp),
                    MakeDoubleChecker<double>())
      .AddAttribute("Ki",
                    "Integral gain for control law",
                    DoubleValue(0.1),
                    MakeDoubleAccessor(&HybridAqmV2QueueDisc::m_ki),
                    MakeDoubleChecker<double>())
      .AddAttribute("UpdateInterval",
                    "How often to update PI",
                    TimeValue(MilliSeconds(3)),
                    MakeTimeAccessor(&HybridAqmV2QueueDisc::m_updateInterval),
                    MakeTimeChecker())
      .AddAttribute("ObservationWindow",
                    "Window for measuring minimum delay",
                    TimeValue(MilliSeconds(50)),
                    MakeTimeAccessor(&HybridAqmV2QueueDisc::m_observationWindow),
                    MakeTimeChecker())
      .AddAttribute("QueueBackstop",
                    "Soft threshold (packets): if exceeded, boost drop probability",
                    UintegerValue(80),
                    MakeUintegerAccessor(&HybridAqmV2QueueDisc::m_queueBackstop),
                    MakeUintegerChecker<uint32_t>())
      ;
  return tid;
}

HybridAqmV2QueueDisc::HybridAqmV2QueueDisc()
  : QueueDisc(QueueDiscSizePolicy::SINGLE_INTERNAL_QUEUE),
    m_targetDelay(MilliSeconds(5)),
    m_maxDelay(MilliSeconds(20)),
    m_kp(0.5),
    m_ki(0.1),
    m_updateInterval(MilliSeconds(3)),
    m_observationWindow(MilliSeconds(50)),
    m_queueBackstop(80),
    m_currentDropProb(0.0),
    m_integralError(0.0),
    m_lastUpdate(Seconds(0)),
    m_lastResetTime(Seconds(0)),
    m_minQueueDelay(Time::Max())
{ 
  NS_LOG_FUNCTION(this);
  m_rand = CreateObject<UniformRandomVariable> ();
}

HybridAqmV2QueueDisc::~HybridAqmV2QueueDisc()
{
  NS_LOG_FUNCTION(this);
}

void
HybridAqmV2QueueDisc::UpdateDropProbability(Time queueDelay)
{
  Time now = Simulator::Now();

  // Track minimum delay in observation window . Idea stolen from Codel
  if (queueDelay < m_minQueueDelay)
    {
      m_minQueueDelay = queueDelay;
    }

  // if trying to update the prob too soon , abort
  if (now - m_lastUpdate < m_updateInterval)
    {
      return;
    }
  m_lastUpdate = now;

  // Use minimum delay for error calculation or current delay if min delay isnt avlble

  double minDelayUs = m_minQueueDelay.GetMicroSeconds();
  double currentDelayUs = queueDelay.GetMicroSeconds();
  double targetUs = m_targetDelay.GetMicroSeconds();
  
  double delayUs = (m_minQueueDelay < Time::Max()) ? minDelayUs : currentDelayUs;
  double error = delayUs - targetUs;

  //so that integral  error doesnt blow up 
  if (std::abs(error) < 100.0) 
    {
      m_integralError = 0.0;
    }
  else
    {
      m_integralError += error;
      double maxIntegral = 50000.0;
      if (m_integralError > maxIntegral) m_integralError = maxIntegral;
      if (m_integralError < -maxIntegral) m_integralError = -maxIntegral;
    }

  //idea stolen from PI control law
  
  double control = m_kp * error + m_ki * m_integralError;
  double newProb = m_currentDropProb + control / 50000.0;
  
  //clamping again
  if (newProb < 0.0) newProb = 0.0;
  if (newProb > 0.99) newProb = 0.99;
  m_currentDropProb = newProb;

  // SAFETY MODE
  if (currentDelayUs > m_maxDelay.GetMicroSeconds())
    {
       // If over max delay, ensure aggressive drop to drain queue quickly.
       // User requested close to 80%, so we boost significantly.
       double safetyProb = std::max(m_currentDropProb * 2.0, 0.80); 
       m_currentDropProb = std::min(0.99, safetyProb);
    }

  //  If queue buildup exceeds threshold, aggressively increase drops (stolen from queue length based AQM like red)
  // This prevents catastrophic backlog formation in single-flow scenarios
  uint32_t currentPackets = GetInternalQueue(0)->GetNPackets();
  if (currentPackets > m_queueBackstop)
    {
      // Queue is getting too large: boost drop probability
      double overflow = (double)(currentPackets - m_queueBackstop);
      double boostFactor = 1.0 + (overflow / 5.0); 
      
      // Ensure we have a significant base probability (e.g. 10%) before boosting
      double baseProb = std::max(m_currentDropProb, 0.10); 
      m_currentDropProb = std::min(0.99, baseProb * boostFactor);
    }

  // Periodically resetting  of observation window 
  if (now - m_lastResetTime > m_observationWindow)
    {
      m_minQueueDelay = queueDelay; 
      m_integralError = 0.0;
      m_lastResetTime = now;
    }
}

bool
HybridAqmV2QueueDisc::DoEnqueue(Ptr<QueueDiscItem> item)
{
  NS_LOG_FUNCTION(this << item);

  item->SetTimeStamp(Simulator::Now());

  Time queueDelay = Seconds(0);
  Ptr<const QueueDiscItem> front = GetInternalQueue(0)->Peek();
  if (front)
    {
      queueDelay = Simulator::Now() - front->GetTimeStamp();
    }

  UpdateDropProbability(queueDelay);

  double rnd = m_rand->GetValue();
  if (rnd < m_currentDropProb)
    {
      DropBeforeEnqueue(item, OVERLIMIT_DROP);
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
HybridAqmV2QueueDisc::DoDequeue(void)
{
  NS_LOG_FUNCTION(this);
  Ptr<QueueDiscItem> item = GetInternalQueue(0)->Dequeue();
  if (!item)
    {
      return nullptr;
    }
  return item;
}

bool
HybridAqmV2QueueDisc::CheckConfig()
{
  NS_LOG_FUNCTION(this);

  if (GetNQueueDiscClasses() > 0)
    {
      NS_LOG_ERROR("HybridAqmV2QueueDisc cannot have classes");
      return false;
    }
  if (GetNPacketFilters() > 0)
    {
      NS_LOG_ERROR("HybridAqmV2QueueDisc cannot have packet filters");
      return false;
    }

  if (GetNInternalQueues() == 0)
    {
      AddInternalQueue(
        CreateObjectWithAttributes<DropTailQueue<QueueDiscItem>>(
          "MaxSize", QueueSizeValue(GetMaxSize())));
    }

  if (GetNInternalQueues() != 1)
    {
      NS_LOG_ERROR("HybridAqmV2QueueDisc requires exactly 1 internal queue");
      return false;
    }

  return true;
}

void
HybridAqmV2QueueDisc::InitializeParams()
{
  NS_LOG_FUNCTION(this);
  NS_LOG_INFO("HybridAQM v2 initializing. TargetDelay="
              << m_targetDelay.GetMilliSeconds() << "ms  MaxDelay="
              << m_maxDelay.GetMilliSeconds() << "ms  Kp=" << m_kp
              << "  Ki=" << m_ki << "  UpdateInterval="
              << m_updateInterval.GetMilliSeconds() << "ms  QueueBackstop="
              << m_queueBackstop << " packets");

  m_currentDropProb = 0.0;
  m_integralError = 0.0;
  m_lastUpdate = Seconds(0);
  m_lastResetTime = Seconds(0);
  m_minQueueDelay = Time::Max();
}

int64_t
HybridAqmV2QueueDisc::AssignStreams(int64_t stream)
{
  NS_LOG_FUNCTION(this << stream);
  m_rand->SetStream(stream);
  return 1;
}

} // namespace ns3
