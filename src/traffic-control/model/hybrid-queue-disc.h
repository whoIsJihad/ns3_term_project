#ifndef HYBRID_QUEUE_DISC_H
#define HYBRID_QUEUE_DISC_H

#include "ns3/queue-disc.h"
#include "ns3/nstime.h"

namespace ns3 {

class HybridQueueDisc : public QueueDisc
{
public:
  static TypeId GetTypeId (void);
  HybridQueueDisc ();
  virtual ~HybridQueueDisc ();

protected:
  // overrides from QueueDisc
  virtual bool DoEnqueue (Ptr<QueueDiscItem> item) override;
  virtual Ptr<QueueDiscItem> DoDequeue (void) override;

private:
  void UpdateDropProbability (Time queueDelay);

  // parameters
  Time m_targetDelay;
  Time m_maxDelay;
  double m_kp;
  double m_ki;
  Time m_updateInterval;
  Time m_observationWindow;

  // state
  double m_currentDropProb;
  double m_integralError;
  Time m_lastUpdate;
  Time m_lastResetTime;
  Time m_minQueueDelay;

  Ptr<UniformRandomVariable> m_rand;
};

} // namespace ns3

#endif // HYBRID_QUEUE_DISC_H