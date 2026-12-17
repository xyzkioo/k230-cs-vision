#!/usr/bin/env python3
"""
单应性矩阵 H 与槽口 slot_roi 一键标定工具（仅依赖 numpy + matplotlib，无需 OpenCV）
"""

import argparse
from typing import List, Tuple
import numpy as np


def compute_homography_dlt(
    img_pts: List[Tuple[float, float]],
    ground_pts: List[Tuple[float, float]],
) -> np.ndarray:
    if len(img_pts) < 4 or len(img_pts) != len(ground_pts):
        raise ValueError("至少需要 4 组一一对应的像素点与地面毫米坐标点。")

    src = np.asarray(img_pts, dtype=np.float64)
    dst = np.asarray(ground_pts, dtype=np.float64)

    def normalize(pts: np.ndarray) -> Tuple[np.ndarray, np.ndarray]:
        mean = pts.mean(axis=0)
        shifted = pts - mean
        scale = np.sqrt(2.0) / (np.mean(np.linalg.norm(shifted, axis=1)) + 1e-12)
        T = np.array([
            [scale, 0.0, -scale * mean[0]],
            [0.0, scale, -scale * mean[1]],
            [0.0, 0.0, 1.0],
        ], dtype=np.float64)
        pts_h = np.column_stack([pts, np.ones(len(pts))])
        norm_pts = (T @ pts_h.T).T
        return norm_pts[:, :2], T

    src_n, T_src = normalize(src)
    dst_n, T_dst = normalize(dst)

    rows = []
    for (u, v), (x, y) in zip(src_n, dst_n):
        rows.append([-u, -v, -1.0, 0.0, 0.0, 0.0, x * u, x * v, x])
        rows.append([0.0, 0.0, 0.0, -u, -v, -1.0, y * u, y * v, y])
    A = np.asarray(rows, dtype=np.float64)
    _, _, Vt = np.linalg.svd(A)
    H_norm = Vt[-1].reshape(3, 3)

    H = np.linalg.inv(T_dst) @ H_norm @ T_src
    if abs(H[2, 2]) > 1e-12:
        H /= H[2, 2]
    return H


def evaluate_reprojection_error(
    H: np.ndarray,
    img_pts: List[Tuple[float, float]],
    ground_pts: List[Tuple[float, float]],
) -> float:
    errs = []
    for (u, v), (gx, gy) in zip(img_pts, ground_pts):
        p = H @ np.array([u, v, 1.0], dtype=np.float64)
        px, py = p[0] / p[2], p[1] / p[2]
        errs.append(float(np.hypot(px - gx, py - gy)))
    return float(np.mean(errs))


def format_config_snippet(H: np.ndarray, slot_roi: Tuple[int, int, int, int] = None) -> str:
    flat = ", ".join(f"{v:.8f}" for v in H.reshape(-1))
    lines = ["[homography]", f"H = {flat}"]
    if slot_roi is not None:
        x, y, w, h = slot_roi
        lines = ["[slot]", "enable_slot_check = 1", f"slot_roi = {x}, {y}, {w}, {h}", ""] + lines
    return "\n".join(lines)


def parse_points_arg(spec: str) -> Tuple[List[Tuple[float, float]], List[Tuple[float, float]]]:
    img_pts, ground_pts = [], []
    for pair in spec.split(";"):
        pair = pair.strip()
        if not pair:
            continue
        left, right = pair.split(":")
        u, v = [float(s.strip()) for s in left.split(",")]
        x, y = [float(s.strip()) for s in right.split(",")]
        img_pts.append((u, v))
        ground_pts.append((x, y))
    return img_pts, ground_pts


def interactive_calibrate(image_path: str) -> None:
    import matplotlib.pyplot as plt
    import matplotlib.image as mpimg

    img = mpimg.imread(image_path)
    fig, ax = plt.subplots(figsize=(11, 6.5))
    ax.imshow(img)
    ax.set_title("Step 1: 依次左键点击 4 个地面已知坐标标定点")
    pts = plt.ginput(4, timeout=0)
    if len(pts) < 4:
        return

    ground_pts: List[Tuple[float, float]] = []
    for i, (u, v) in enumerate(pts):
        ax.scatter([u], [v], c="lime", s=60)
        ax.text(u + 8, v - 8, f"P{i+1}", color="yellow", fontsize=11, fontweight="bold")
        fig.canvas.draw()
        raw = input(f"请输入第 {i+1} 个点 ({u:.1f}, {v:.1f}) 的真实地面坐标 x_mm,y_mm (前正左正，如 400,150): ")
        x, y = [float(s.strip()) for s in raw.replace("，", ",").split(",")]
        ground_pts.append((x, y))

    ax.set_title("Step 2: 依次点击底部 U 型限位槽的 [左上角] 和 [右下角] (共 2 点)")
    fig.canvas.draw()
    roi_pts = plt.ginput(2, timeout=0)
    plt.close(fig)

    slot_roi = None
    if len(roi_pts) == 2:
        x1, y1 = roi_pts[0]
        x2, y2 = roi_pts[1]
        slot_roi = (int(min(x1, x2)), int(min(y1, y2)), int(abs(x2 - x1)), int(abs(y2 - y1)))

    H = compute_homography_dlt(pts, ground_pts)
    err = evaluate_reprojection_error(H, pts, ground_pts)
    print(f"# 平均重投影误差: {err:.2f} mm")
    print(format_config_snippet(H, slot_roi))


def main() -> None:
    parser = argparse.ArgumentParser(description="K230 象棋地面单应性矩阵 H & 槽口 ROI 标定工具")
    parser.add_argument("--image", help="K230 保存的标定 BMP 图像路径")
    parser.add_argument("--points", help="非交互格式: 'u1,v1:x1,y1;...'")
    args = parser.parse_args()

    if args.points:
        img_pts, ground_pts = parse_points_arg(args.points)
        H = compute_homography_dlt(img_pts, ground_pts)
        err = evaluate_reprojection_error(H, img_pts, ground_pts)
        print(f"# 平均重投影误差: {err:.3f} mm")
        print(format_config_snippet(H))
    elif args.image:
        interactive_calibrate(args.image)
    else:
        parser.print_help()


if __name__ == "__main__":
    main()
