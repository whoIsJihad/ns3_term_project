#!/usr/bin/env python3
"""
Interactive WiFi traffic playground (pygame).

Goal:
- Moving nodes in a shared wireless area.
- Many simultaneous flows.
- Toggle single-bottleneck mode on/off.
- Tune knobs live (nodes, flows, pps, queue size, node speed, etc.).
- Visualize packet movement and queue pressure.
- Show real-time metrics (PDR, drops, throughput, delay).

Controls:
- Mouse click on + / - buttons to tune knobs.
- Click toggle buttons for singleBottleneck and pause.
- R: regenerate flow mapping (when non-bottleneck mode).
- S: save current frame PNG.
- ESC: quit.

This is a visual playground to reason about traffic dynamics. It is not a full ns-3 replacement.
"""

import argparse
import math
import os
import random
import time
from dataclasses import dataclass


ALGORITHMS = ["droptail", "red", "codel", "pie", "hybrid"]


@dataclass
class Node:
    x: float
    y: float
    vx: float
    vy: float


@dataclass
class Flow:
    flow_id: int
    src: int
    dst: int
    port: int
    color: tuple
    queue_count: int = 0
    packet_accum: float = 0.0
    generated: int = 0
    sent: int = 0
    delivered: int = 0
    dropped: int = 0


@dataclass
class Packet:
    flow_index: int
    progress: float
    birth_time: float


@dataclass
class Button:
    key: str
    label: str
    x: int
    y: int
    w: int
    h: int

    def hit(self, px: int, py: int) -> bool:
        return self.x <= px <= self.x + self.w and self.y <= py <= self.y + self.h


def clamp(v, lo, hi):
    return max(lo, min(hi, v))


def random_unit_vector(rng: random.Random):
    ang = rng.uniform(0.0, 2.0 * math.pi)
    return math.cos(ang), math.sin(ang)


def make_nodes(n_nodes, area, rng):
    x0, y0, w, h = area
    nodes = []
    for _ in range(n_nodes):
        x = rng.uniform(x0 + 40, x0 + w - 40)
        y = rng.uniform(y0 + 40, y0 + h - 40)
        vx, vy = random_unit_vector(rng)
        nodes.append(Node(x=x, y=y, vx=vx, vy=vy))
    return nodes


def make_flow_colors(n_flows):
    colors = []
    for i in range(n_flows):
        hue = (i / max(n_flows, 1)) * 360.0
        # Soft HSV-like mapping without extra deps
        r = int(128 + 127 * math.sin(math.radians(hue)))
        g = int(128 + 127 * math.sin(math.radians(hue + 120)))
        b = int(128 + 127 * math.sin(math.radians(hue + 240)))
        colors.append((clamp(r, 30, 255), clamp(g, 30, 255), clamp(b, 30, 255)))
    return colors


def rebuild_flows(state, rng):
    state["flows"].clear()
    state["packets"].clear()
    state["node_send_credit"] = [0.0] * state["n_nodes"]

    colors = make_flow_colors(state["n_flows"])
    hotspot = clamp(state["hotspot_node"], 0, state["n_nodes"] - 1)
    receiver = clamp(state["bottleneck_receiver"], 0, state["n_nodes"] - 1)
    state["hotspot_node"] = hotspot
    state["bottleneck_receiver"] = receiver

    for i in range(state["n_flows"]):
        if state["single_bottleneck"]:
            src = hotspot
            dst = receiver
            if dst == src:
                dst = (src + 1) % state["n_nodes"]
        else:
            src = rng.randrange(state["n_nodes"])
            dst = rng.randrange(state["n_nodes"])
            if dst == src:
                dst = (dst + 1) % state["n_nodes"]

        state["flows"].append(
            Flow(
                flow_id=i,
                src=src,
                dst=dst,
                port=state["base_port"] + i,
                color=colors[i],
            )
        )

    state["stats"] = {
        "generated": 0,
        "sent": 0,
        "delivered": 0,
        "dropped": 0,
        "delay_sum_ms": 0.0,
        "sim_time": 0.0,
    }

    # For source scheduling fairness
    state["src_to_flows"] = {i: [] for i in range(state["n_nodes"])}
    for idx, flow in enumerate(state["flows"]):
        state["src_to_flows"][flow.src].append(idx)
    state["src_rr_index"] = {i: 0 for i in range(state["n_nodes"])}


def update_nodes(state, dt, rng):
    x0, y0, w, h = state["area"]
    speed = state["node_speed"]
    if speed <= 0:
        return

    turn_prob = 0.35
    for n in state["nodes"]:
        if rng.random() < turn_prob * dt:
            n.vx, n.vy = random_unit_vector(rng)

        n.x += n.vx * speed * dt
        n.y += n.vy * speed * dt

        if n.x < x0 + 20:
            n.x = x0 + 20
            n.vx *= -1
        elif n.x > x0 + w - 20:
            n.x = x0 + w - 20
            n.vx *= -1

        if n.y < y0 + 20:
            n.y = y0 + 20
            n.vy *= -1
        elif n.y > y0 + h - 20:
            n.y = y0 + h - 20
            n.vy *= -1


def generate_packets_into_queues(state, dt, rng):
    pps = state["packets_per_second"]
    qmax = state["queue_size_packets"]

    for flow in state["flows"]:
        flow.packet_accum += pps * dt
        to_gen = int(flow.packet_accum)
        if to_gen <= 0:
            continue
        flow.packet_accum -= to_gen

        flow.generated += to_gen
        state["stats"]["generated"] += to_gen

        # Algorithm-dependent early drop before hard queue overflow.
        p_early = early_drop_probability(state, flow)
        early_drop = 0
        if p_early > 0.0:
            for _ in range(to_gen):
                if rng.random() < p_early:
                    early_drop += 1

        after_early = to_gen - early_drop
        free = max(0, qmax - flow.queue_count)
        accepted = min(free, after_early)
        overflow_drop = after_early - accepted
        dropped = early_drop + overflow_drop

        flow.queue_count += accepted
        flow.dropped += dropped
        state["stats"]["dropped"] += dropped


def _pick_next_flow_for_source(state, src):
    candidates = state["src_to_flows"].get(src, [])
    if not candidates:
        return None

    rr = state["src_rr_index"][src]
    n = len(candidates)
    for k in range(n):
        idx = candidates[(rr + k) % n]
        if state["flows"][idx].queue_count > 0:
            state["src_rr_index"][src] = (rr + k + 1) % n
            return idx
    return None


def dequeue_to_inflight(state, dt, now):
    cap = state["tx_capacity_pps"]
    for src in range(state["n_nodes"]):
        state["node_send_credit"][src] += cap * dt
        sends = int(state["node_send_credit"][src])
        if sends <= 0:
            continue
        state["node_send_credit"][src] -= sends

        for _ in range(sends):
            fidx = _pick_next_flow_for_source(state, src)
            if fidx is None:
                break

            flow = state["flows"][fidx]
            flow.queue_count -= 1
            flow.sent += 1
            state["stats"]["sent"] += 1

            state["packets"].append(Packet(flow_index=fidx, progress=0.0, birth_time=now))


def update_inflight(state, dt, now):
    speed = state["packet_travel_speed"]
    survivors = []
    for pkt in state["packets"]:
        flow = state["flows"][pkt.flow_index]
        src = state["nodes"][flow.src]
        dst = state["nodes"][flow.dst]

        dist = math.hypot(dst.x - src.x, dst.y - src.y)
        if dist < 1.0:
            dist = 1.0

        pkt.progress += (speed * dt) / dist
        if pkt.progress >= 1.0:
            flow.delivered += 1
            state["stats"]["delivered"] += 1
            state["stats"]["delay_sum_ms"] += (now - pkt.birth_time) * 1000.0
        else:
            survivors.append(pkt)

    state["packets"] = survivors


def calc_metrics(state):
    s = state["stats"]
    generated = max(1, s["generated"])
    delivered = s["delivered"]
    dropped = s["dropped"]

    pdr = delivered * 100.0 / generated
    drop_ratio = dropped * 100.0 / generated

    throughput_mbps = 0.0
    if s["sim_time"] > 0.0:
        throughput_mbps = (delivered * state["packet_size"] * 8.0) / (s["sim_time"] * 1e6)

    avg_delay_ms = 0.0
    if delivered > 0:
        avg_delay_ms = s["delay_sum_ms"] / delivered

    return {
        "pdr": pdr,
        "drop_ratio": drop_ratio,
        "throughput_mbps": throughput_mbps,
        "avg_delay_ms": avg_delay_ms,
    }


def _red_drop_prob(q_ratio):
    if q_ratio <= 0.25:
        return 0.0
    return clamp((q_ratio - 0.25) / 0.75 * 0.25, 0.0, 0.25)


def _codel_drop_prob(queue_delay_ms):
    target_ms = 30.0
    if queue_delay_ms <= target_ms:
        return 0.0
    return clamp((queue_delay_ms - target_ms) / 200.0 * 0.35, 0.0, 0.35)


def _pie_drop_prob(q_ratio):
    target_ratio = 0.20
    if q_ratio <= target_ratio:
        return 0.0
    return clamp((q_ratio - target_ratio) * 0.50, 0.0, 0.40)


def early_drop_probability(state, flow):
    algo = state["algorithm"]
    if algo == "droptail":
        return 0.0

    qmax = max(1, state["queue_size_packets"])
    q_ratio = clamp(flow.queue_count / qmax, 0.0, 1.0)
    service_pps = max(1.0, state["tx_capacity_pps"])
    queue_delay_ms = (flow.queue_count / service_pps) * 1000.0

    red_p = _red_drop_prob(q_ratio)
    codel_p = _codel_drop_prob(queue_delay_ms)
    pie_p = _pie_drop_prob(q_ratio)

    if algo == "red":
        return red_p
    if algo == "codel":
        return codel_p
    if algo == "pie":
        return pie_p
    if algo == "hybrid":
        return clamp(max(red_p, 0.7 * codel_p + 0.3 * pie_p), 0.0, 0.5)

    return 0.0


def draw_text(screen, font, text, x, y, color):
    img = font.render(text, True, color)
    screen.blit(img, (x, y))


def build_buttons(panel_x):
    buttons = []
    y = 100
    row_h = 32

    def add_stepper(key_minus, key_plus, label, y_pos):
        buttons.append(Button(key_minus, "-", panel_x + 260, y_pos, 28, 24))
        buttons.append(Button(key_plus, "+", panel_x + 294, y_pos, 28, 24))
        buttons.append(Button(f"lbl_{label}", label, panel_x + 18, y_pos, 220, 24))

    add_stepper("n_nodes_dec", "n_nodes_inc", "Nodes", y)
    y += row_h
    add_stepper("algo_prev", "algo_next", "Algorithm", y)
    y += row_h
    add_stepper("n_flows_dec", "n_flows_inc", "Flows", y)
    y += row_h
    add_stepper("pps_dec", "pps_inc", "Packets/s per flow", y)
    y += row_h
    add_stepper("pkt_dec", "pkt_inc", "Packet size (bytes)", y)
    y += row_h
    add_stepper("q_dec", "q_inc", "Queue size (packets)", y)
    y += row_h
    add_stepper("speed_dec", "speed_inc", "Node speed (px/s)", y)
    y += row_h
    add_stepper("cap_dec", "cap_inc", "TX capacity (pkt/s/node)", y)
    y += row_h
    add_stepper("travel_dec", "travel_inc", "Packet travel speed", y)
    y += row_h
    add_stepper("hot_dec", "hot_inc", "Hotspot node", y)
    y += row_h
    add_stepper("recv_dec", "recv_inc", "Receiver node", y)

    y += 36
    buttons.append(Button("toggle_bottleneck", "Toggle singleBottleneck", panel_x + 18, y, 304, 30))
    y += 38
    buttons.append(Button("toggle_pause", "Pause / Resume", panel_x + 18, y, 304, 30))
    y += 38
    buttons.append(Button("regen_flows", "Rebuild flow mapping (R)", panel_x + 18, y, 304, 30))
    y += 38
    buttons.append(Button("reset_stats", "Reset stats", panel_x + 18, y, 304, 30))
    y += 38
    buttons.append(Button("save_frame", "Save frame (S)", panel_x + 18, y, 304, 30))

    return buttons


def draw_button(screen, button, font, colors, is_label=False):
    import pygame

    if is_label:
        draw_text(screen, font, button.label, button.x, button.y + 3, colors["text"])
        return

    pygame.draw.rect(screen, colors["button_bg"], (button.x, button.y, button.w, button.h), border_radius=5)
    pygame.draw.rect(screen, colors["button_border"], (button.x, button.y, button.w, button.h), 1, border_radius=5)
    tw = font.size(button.label)[0]
    draw_text(screen, font, button.label, button.x + (button.w - tw) // 2, button.y + 4, colors["text"])


def apply_button_action(state, action, rng):
    changed_layout = False
    changed_flows = False

    if action == "n_nodes_inc":
        state["n_nodes"] = clamp(state["n_nodes"] + 1, 4, 60)
        changed_layout = True
    elif action == "n_nodes_dec":
        state["n_nodes"] = clamp(state["n_nodes"] - 1, 4, 60)
        changed_layout = True
    elif action == "n_flows_inc":
        state["n_flows"] = clamp(state["n_flows"] + 1, 1, 400)
        changed_flows = True
    elif action == "n_flows_dec":
        state["n_flows"] = clamp(state["n_flows"] - 1, 1, 400)
        changed_flows = True
    elif action == "algo_next":
        idx = ALGORITHMS.index(state["algorithm"])
        state["algorithm"] = ALGORITHMS[(idx + 1) % len(ALGORITHMS)]
    elif action == "algo_prev":
        idx = ALGORITHMS.index(state["algorithm"])
        state["algorithm"] = ALGORITHMS[(idx - 1) % len(ALGORITHMS)]
    elif action == "pps_inc":
        state["packets_per_second"] = clamp(state["packets_per_second"] + 20, 1, 5000)
    elif action == "pps_dec":
        state["packets_per_second"] = clamp(state["packets_per_second"] - 20, 1, 5000)
    elif action == "pkt_inc":
        state["packet_size"] = clamp(state["packet_size"] + 64, 64, 4096)
    elif action == "pkt_dec":
        state["packet_size"] = clamp(state["packet_size"] - 64, 64, 4096)
    elif action == "q_inc":
        state["queue_size_packets"] = clamp(state["queue_size_packets"] + 5, 1, 2000)
    elif action == "q_dec":
        state["queue_size_packets"] = clamp(state["queue_size_packets"] - 5, 1, 2000)
    elif action == "speed_inc":
        state["node_speed"] = clamp(state["node_speed"] + 10, 0, 400)
    elif action == "speed_dec":
        state["node_speed"] = clamp(state["node_speed"] - 10, 0, 400)
    elif action == "cap_inc":
        state["tx_capacity_pps"] = clamp(state["tx_capacity_pps"] + 20, 1, 5000)
    elif action == "cap_dec":
        state["tx_capacity_pps"] = clamp(state["tx_capacity_pps"] - 20, 1, 5000)
    elif action == "travel_inc":
        state["packet_travel_speed"] = clamp(state["packet_travel_speed"] + 40, 60, 3000)
    elif action == "travel_dec":
        state["packet_travel_speed"] = clamp(state["packet_travel_speed"] - 40, 60, 3000)
    elif action == "hot_inc":
        state["hotspot_node"] = (state["hotspot_node"] + 1) % state["n_nodes"]
        changed_flows = True
    elif action == "hot_dec":
        state["hotspot_node"] = (state["hotspot_node"] - 1) % state["n_nodes"]
        changed_flows = True
    elif action == "recv_inc":
        state["bottleneck_receiver"] = (state["bottleneck_receiver"] + 1) % state["n_nodes"]
        changed_flows = True
    elif action == "recv_dec":
        state["bottleneck_receiver"] = (state["bottleneck_receiver"] - 1) % state["n_nodes"]
        changed_flows = True
    elif action == "toggle_bottleneck":
        state["single_bottleneck"] = not state["single_bottleneck"]
        changed_flows = True
    elif action == "toggle_pause":
        state["paused"] = not state["paused"]
    elif action == "regen_flows":
        state["flow_seed"] += 1
        changed_flows = True
    elif action == "reset_stats":
        rebuild_flows(state, rng)
    elif action == "save_frame":
        state["save_requested"] = True

    if changed_layout:
        state["nodes"] = make_nodes(state["n_nodes"], state["area"], rng)
        state["flow_seed"] += 1
        changed_flows = True

    if changed_flows:
        local_rng = random.Random(state["flow_seed"])
        rebuild_flows(state, local_rng)


def run(args):
    try:
        import pygame
    except ImportError as exc:
        raise RuntimeError(
            "pygame not installed. Use: "
            "/home/jihad/ns-allinone-3.43/ns-3.43/.venv/bin/python -m pip install pygame"
        ) from exc

    pygame.init()
    pygame.display.set_caption("WiFi AQM Playground (moving nodes + knobs)")

    width, height = args.width, args.height
    screen = pygame.display.set_mode((width, height))
    clock = pygame.time.Clock()

    title_font = pygame.font.SysFont("DejaVu Sans", 27)
    text_font = pygame.font.SysFont("DejaVu Sans", 18)
    small_font = pygame.font.SysFont("DejaVu Sans", 15)

    panel_x = int(width * 0.66)
    area = (20, 90, panel_x - 40, height - 120)

    global_rng = random.Random(args.seed)

    state = {
        "n_nodes": args.nNodes,
        "algorithm": args.algorithm,
        "n_flows": args.nFlows,
        "packets_per_second": args.packetsPerSecond,
        "packet_size": args.packetSize,
        "queue_size_packets": args.queueSizePackets,
        "single_bottleneck": bool(args.singleBottleneck),
        "hotspot_node": args.hotspotNode,
        "bottleneck_receiver": args.bottleneckReceiver,
        "tx_capacity_pps": args.txCapacityPps,
        "node_speed": args.nodeSpeed,
        "packet_travel_speed": args.packetTravelSpeed,
        "base_port": args.basePort,
        "nodes": [],
        "flows": [],
        "packets": [],
        "node_send_credit": [],
        "src_to_flows": {},
        "src_rr_index": {},
        "stats": {},
        "paused": False,
        "save_requested": bool(args.saveFrame),
        "flow_seed": args.seed,
        "area": area,
    }

    state["nodes"] = make_nodes(state["n_nodes"], area, global_rng)
    rebuild_flows(state, random.Random(state["flow_seed"]))

    colors = {
        "bg": (244, 247, 252),
        "panel_bg": (255, 255, 255),
        "panel_border": (209, 213, 219),
        "title": (17, 24, 39),
        "text": (55, 65, 81),
        "muted": (107, 114, 128),
        "node": (99, 102, 241),
        "hotspot": (220, 38, 38),
        "receiver": (14, 116, 144),
        "queue_ring": (245, 158, 11),
        "packet": (34, 197, 94),
        "button_bg": (248, 250, 252),
        "button_border": (203, 213, 225),
        "area_border": (148, 163, 184),
    }

    buttons = build_buttons(panel_x)

    start_t = time.perf_counter()
    prev_t = start_t
    running = True
    while running:
        now = time.perf_counter()
        dt = now - prev_t
        prev_t = now
        dt = min(dt, 0.05)

        for ev in pygame.event.get():
            if ev.type == pygame.QUIT:
                running = False
            elif ev.type == pygame.KEYDOWN:
                if ev.key == pygame.K_ESCAPE:
                    running = False
                elif ev.key == pygame.K_r:
                    apply_button_action(state, "regen_flows", global_rng)
                elif ev.key == pygame.K_s:
                    state["save_requested"] = True
                elif ev.key == pygame.K_SPACE:
                    apply_button_action(state, "toggle_pause", global_rng)
                elif ev.key == pygame.K_a:
                    apply_button_action(state, "algo_next", global_rng)
            elif ev.type == pygame.MOUSEBUTTONDOWN and ev.button == 1:
                mx, my = ev.pos
                for b in buttons:
                    if b.key.startswith("lbl_"):
                        continue
                    if b.hit(mx, my):
                        apply_button_action(state, b.key, global_rng)
                        break

        if not state["paused"]:
            update_nodes(state, dt, global_rng)
            generate_packets_into_queues(state, dt, global_rng)
            dequeue_to_inflight(state, dt, now)
            update_inflight(state, dt, now)
            state["stats"]["sim_time"] += dt

        metrics = calc_metrics(state)

        # Draw
        screen.fill(colors["bg"])
        draw_text(screen, title_font, "WiFi AQM Playground (moving nodes + live knobs)", 24, 22, colors["title"])
        draw_text(
            screen,
            text_font,
            "You can stress bottleneck mode or disable it to use many sender->receiver pairs.",
            24,
            56,
            colors["text"],
        )

        # Simulation area
        ax, ay, aw, ah = state["area"]
        pygame.draw.rect(screen, (255, 255, 255), (ax, ay, aw, ah), border_radius=10)
        pygame.draw.rect(screen, colors["area_border"], (ax, ay, aw, ah), 2, border_radius=10)

        # Draw flows (max to keep rendering sane)
        max_draw_flows = min(len(state["flows"]), 180)
        for fidx in range(max_draw_flows):
            flow = state["flows"][fidx]
            s = state["nodes"][flow.src]
            d = state["nodes"][flow.dst]
            pygame.draw.line(screen, flow.color, (int(s.x), int(s.y)), (int(d.x), int(d.y)), 1)

        # Draw packets (max cap to prevent FPS collapse)
        for pkt in state["packets"][:2000]:
            flow = state["flows"][pkt.flow_index]
            s = state["nodes"][flow.src]
            d = state["nodes"][flow.dst]
            x = s.x + (d.x - s.x) * pkt.progress
            y = s.y + (d.y - s.y) * pkt.progress
            pygame.draw.circle(screen, colors["packet"], (int(x), int(y)), 2)

        # Draw nodes + queue pressure ring
        max_q = max(1, state["queue_size_packets"])
        per_node_queue = [0] * state["n_nodes"]
        for f in state["flows"]:
            per_node_queue[f.src] += f.queue_count

        for i, node in enumerate(state["nodes"]):
            fill = colors["node"]
            if i == state["hotspot_node"]:
                fill = colors["hotspot"]
            elif i == state["bottleneck_receiver"]:
                fill = colors["receiver"]

            q_ratio = clamp(per_node_queue[i] / max_q, 0.0, 1.0)
            ring = int(24 + q_ratio * 16)
            pygame.draw.circle(screen, colors["queue_ring"], (int(node.x), int(node.y)), ring, 1)
            pygame.draw.circle(screen, fill, (int(node.x), int(node.y)), 10)
            pygame.draw.circle(screen, (15, 23, 42), (int(node.x), int(node.y)), 10, 1)
            draw_text(screen, small_font, str(i), int(node.x + 11), int(node.y - 7), colors["text"])

        # Right panel
        pygame.draw.rect(screen, colors["panel_bg"], (panel_x, 90, width - panel_x - 20, height - 110), border_radius=10)
        pygame.draw.rect(screen, colors["panel_border"], (panel_x, 90, width - panel_x - 20, height - 110), 1, border_radius=10)
        draw_text(screen, text_font, "Knobs (click buttons)", panel_x + 18, 100, colors["title"])

        # Button labels and values
        values = {
            "Nodes": state["n_nodes"],
            "Algorithm": state["algorithm"],
            "Flows": state["n_flows"],
            "Packets/s per flow": state["packets_per_second"],
            "Packet size (bytes)": state["packet_size"],
            "Queue size (packets)": state["queue_size_packets"],
            "Node speed (px/s)": state["node_speed"],
            "TX capacity (pkt/s/node)": state["tx_capacity_pps"],
            "Packet travel speed": state["packet_travel_speed"],
            "Hotspot node": state["hotspot_node"],
            "Receiver node": state["bottleneck_receiver"],
        }

        for b in buttons:
            if b.key.startswith("lbl_"):
                lbl = b.label
                draw_button(screen, b, small_font, colors, is_label=True)
                draw_text(screen, small_font, str(values.get(lbl, "")), b.x + 166, b.y + 3, colors["title"])
            else:
                draw_button(screen, b, small_font, colors, is_label=False)

        # Runtime stats are placed dynamically below controls so they never overlap.
        controls_bottom = max((b.y + b.h for b in buttons if not b.key.startswith("lbl_")), default=170)
        sy = controls_bottom + 18
        panel_bottom = height - 20

        draw_text(screen, text_font, "Live Metrics", panel_x + 18, sy, colors["title"])
        sy += 26

        metric_lines = [
            f"algorithm: {state['algorithm']}",
            f"mode: {'single_bottleneck' if state['single_bottleneck'] else 'multi_pair'}",
            f"generated: {state['stats']['generated']}",
            f"sent: {state['stats']['sent']}",
            f"delivered: {state['stats']['delivered']}",
            f"dropped: {state['stats']['dropped']}",
            f"PDR: {metrics['pdr']:.2f}%",
            f"DropRatio: {metrics['drop_ratio']:.2f}%",
            f"Throughput: {metrics['throughput_mbps']:.3f} Mbps",
            f"Avg Delay: {metrics['avg_delay_ms']:.2f} ms",
            f"In-flight packets: {len(state['packets'])}",
            f"Paused: {state['paused']}",
        ]

        line_h = 19
        for line in metric_lines:
            if sy + line_h > panel_bottom - 8:
                draw_text(screen, small_font, "... enlarge window to see all metrics ...", panel_x + 18, sy, colors["muted"])
                break
            draw_text(screen, small_font, line, panel_x + 18, sy, colors["text"])
            sy += line_h

        draw_text(screen, small_font, "Hotkeys: A algorithm, SPACE pause, R rebuild flows, S save frame, ESC quit", 24, height - 30, colors["muted"])

        if state["save_requested"]:
            out = args.saveFrame if args.saveFrame else "experiment_results_wireless/aqm_playground_frame.png"
            out_dir = os.path.dirname(out)
            if out_dir:
                os.makedirs(out_dir, exist_ok=True)
            pygame.image.save(screen, out)
            print(f"Saved frame: {out}")
            state["save_requested"] = False

        pygame.display.flip()

        if args.duration > 0 and (now - start_t) >= args.duration:
            running = False

        clock.tick(args.fps)

    pygame.quit()


def parse_args():
    p = argparse.ArgumentParser(description="Interactive moving-node WiFi traffic playground")
    p.add_argument("--width", type=int, default=1800)
    p.add_argument("--height", type=int, default=1150)
    p.add_argument("--fps", type=int, default=60)

    p.add_argument("--nNodes", type=int, default=18)
    p.add_argument("--algorithm", type=str, default="hybrid", choices=ALGORITHMS)
    p.add_argument("--nFlows", type=int, default=60)
    p.add_argument("--packetsPerSecond", type=float, default=120.0)
    p.add_argument("--packetSize", type=int, default=1024)
    p.add_argument("--queueSizePackets", type=int, default=120)
    p.add_argument("--singleBottleneck", type=int, default=1)
    p.add_argument("--hotspotNode", type=int, default=0)
    p.add_argument("--bottleneckReceiver", type=int, default=1)
    p.add_argument("--txCapacityPps", type=float, default=500.0)
    p.add_argument("--nodeSpeed", type=float, default=80.0)
    p.add_argument("--packetTravelSpeed", type=float, default=850.0)
    p.add_argument("--basePort", type=int, default=9000)

    p.add_argument("--saveFrame", type=str, default="")
    p.add_argument("--duration", type=float, default=0.0, help="Auto-close after N seconds. 0 keeps window open.")
    p.add_argument("--seed", type=int, default=42)
    return p.parse_args()


def main():
    args = parse_args()

    if args.nNodes < 4:
        raise ValueError("nNodes must be >= 4")
    if args.nFlows < 1:
        raise ValueError("nFlows must be >= 1")

    run(args)


if __name__ == "__main__":
    main()
