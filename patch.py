import sys

file_path = sys.argv[1]
with open(file_path, 'r') as f:
    content = f.read()

old_code = """    double totalThroughput = 0.0;
    double totalDelay = 0.0;
    uint32_t rxPackets = 0, txPackets = 0;

    for (auto const& iter : stats) {
        txPackets += iter.second.txPackets;
        rxPackets += iter.second.rxPackets;
        if (iter.second.rxPackets > 0) {
            totalThroughput += iter.second.rxBytes * 8.0 / (10.0 * 1000 * 1000);
            totalDelay += (iter.second.delaySum.GetSeconds() * 1000.0) / iter.second.rxPackets;
        }
    }

    double pdr = txPackets > 0 ? (double)rxPackets / txPackets * 100 : 0;
    double dropRatio = txPackets > 0 ? (double)(txPackets - rxPackets) / txPackets * 100 : 0;
    
    std::cout << """

new_code = """    double totalThroughput = 0.0;
    double totalDelaySum = 0.0;
    uint32_t totalBytes = 0;
    uint32_t rxPackets = 0, txPackets = 0;

    for (auto const& iter : stats) {
        txPackets += iter.second.txPackets;
        rxPackets += iter.second.rxPackets;
        if (iter.second.rxPackets > 0) {
            totalBytes += iter.second.rxBytes;
            totalDelaySum += iter.second.delaySum.GetSeconds() * 1000.0;
        }
    }

    totalThroughput = (totalBytes * 8.0) / (9.0 * 1000 * 1000); // 9 seconds active time (1.0s to 10.0s)
    double averageDelay = rxPackets > 0 ? (totalDelaySum / rxPackets) : 0.0;

    double pdr = txPackets > 0 ? (double)rxPackets / txPackets * 100 : 0;
    double dropRatio = txPackets > 0 ? (double)(txPackets - rxPackets) / txPackets * 100 : 0;
    
    std::cout << """

if old_code in content:
    content = content.replace(old_code, new_code)
    # Also fix the std::cout print line
    content = content.replace("<< (stats.size() > 0 ? totalDelay / stats.size() : 0) <<", "<< averageDelay <<")
    
    with open(file_path, 'w') as f:
        f.write(content)
