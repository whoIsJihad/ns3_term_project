#ifndef HYBRID_AQM_V2_QUEUE_DISC_H
#define HYBRID_AQM_V2_QUEUE_DISC_H

#include "ns3/queue-disc.h"
#include "ns3/nstime.h"
#include "ns3/random-variable-stream.h"

namespace ns3 {

class HybridAqmV2QueueDisc : public QueueDisc
{
public:
  static TypeId GetTypeId (void);
  HybridAqmV2QueueDisc ();
  virtual ~HybridAqmV2QueueDisc ();

public:
  // Randomness assignment for reproducibility
  int64_t AssignStreams (int64_t stream);

protected:
  // overrides from QueueDisc
  virtual bool DoEnqueue (Ptr<QueueDiscItem> item) override;
  virtual Ptr<QueueDiscItem> DoDequeue (void) override;
  virtual bool CheckConfig (void) override;
  virtual void InitializeParams (void) override;


private:
  static constexpr const char* OVERLIMIT_DROP = "Overlimit drop";

  void UpdateDropProbability (Time queueDelay);

  // parameters
  Time m_targetDelay;
  Time m_maxDelay;
  double m_kp;
  double m_ki;
  Time m_updateInterval;
  Time m_observationWindow;
  uint32_t m_queueBackstop;  // NEW: packets threshold for backstop drops

  // state
  double m_currentDropProb;
  double m_integralError;
  Time m_lastUpdate;
  Time m_lastResetTime;
  Time m_minQueueDelay;

  Ptr<UniformRandomVariable> m_rand;
};

} // namespace ns3

#endif // HYBRID_AQM_V2_QUEUE_DISC_H
