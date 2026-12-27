from manim import *
import numpy as np

# ============================================================
# i^i — HOW ROTATION BECOMES REAL EXPONENTIAL SCALING
#
# Core identity:
#   i = exp(i * (pi/2 + 2*pi*k))
#
# Therefore:
#   i^i = exp(-pi/2 - 2*pi*k)
#
# k =  0 : 0.2078795763  (principal value)
# k =  1 : 0.0003882032
# k = -1 : 111.3177785
#
# The right-hand axis uses logarithmic coordinates:
#   u = ln(x) = -theta
# This makes all three values visible.
# ============================================================

class ImaginaryPower(Scene):

    def construct(self):

        # ----------------------------------------------------
        # COLORS
        # ----------------------------------------------------

        BG = "#030712"
        BLUE = "#38BDF8"
        PURPLE = "#A78BFA"
        YELLOW = "#FACC15"
        GREEN = "#4ADE80"
        RED = "#FB7185"
        MUTED = "#94A3B8"

        self.camera.background_color = BG

        # ----------------------------------------------------
        # ACT 1: i IS A QUARTER TURN
        # ----------------------------------------------------

        title = Text(
            "WHEN A ROTATION BECOMES A REAL NUMBER",
            font_size=32,
            weight=BOLD
        ).to_edge(UP)

        subtitle = MathTex(
            r"i = e^{i\pi/2}",
            font_size=40,
            color=YELLOW
        ).next_to(title, DOWN, buff=0.25)

        self.play(Write(title))
        self.play(Write(subtitle))

        # Complex plane
        plane = ComplexPlane(
            x_range=[-1.8, 1.8, 1],
            y_range=[-1.8, 1.8, 1],
            x_length=5,
            y_length=5,
            background_line_style={
                "stroke_color": BLUE,
                "stroke_opacity": 0.25,
                "stroke_width": 1
            },
            axis_config={
                "color": MUTED,
                "stroke_width": 2
            }
        ).shift(LEFT * 3.4 + DOWN * 0.5)

        self.play(Create(plane))

        # Unit circle
        circle = Circle(
            radius=plane.c2p(1, 0)[0] - plane.c2p(0, 0)[0],
            color=BLUE,
            stroke_width=3
        ).move_to(plane.n2p(0))

        self.play(Create(circle))

        origin = plane.n2p(0)
        point_i = plane.n2p(1j)

        # Real and imaginary axes
        real_label = MathTex("1", color=MUTED).next_to(
            plane.n2p(1), DOWN
        )

        imag_label = MathTex("i", color=YELLOW).next_to(
            point_i, LEFT
        )

        self.play(FadeIn(real_label), FadeIn(imag_label))

        # Rotating radius
        radius = always_redraw(
            lambda: Arrow(
                origin,
                plane.n2p(np.exp(1j * theta.get_value())),
                color=YELLOW,
                buff=0,
                stroke_width=4
            )
        )

        theta = ValueTracker(0)

        self.add(radius)

        moving_dot = always_redraw(
            lambda: Dot(
                plane.n2p(np.exp(1j * theta.get_value())),
                color=YELLOW,
                radius=0.09
            )
        )

        self.add(moving_dot)

        # Angle arc
        angle_arc = always_redraw(
            lambda: Arc(
                radius=0.5,
                start_angle=0,
                angle=theta.get_value(),
                color=YELLOW,
                stroke_width=4
            ).move_to(origin)
        )

        self.add(angle_arc)

        angle_text = MathTex(
            r"\theta = \frac{\pi}{2}",
            color=YELLOW,
            font_size=34
        ).to_edge(DOWN).shift(LEFT * 3)

        self.play(
            theta.animate.set_value(PI / 2),
            run_time=3,
            rate_func=smooth
        )

        self.play(Write(angle_text))

        # i is located at (0,1)
        self.wait()

        # ----------------------------------------------------
        # ACT 2: RAISING TO THE POWER i
        # ----------------------------------------------------

        explanation = MathTex(
            r"i^i = (e^{i\pi/2})^i",
            font_size=40
        ).to_edge(UP).shift(DOWN * 0.9)

        self.play(
            FadeOut(subtitle),
            Write(explanation)
        )

        transformation = MathTex(
            r"= e^{i\cdot i\pi/2}",
            r"= e^{-\pi/2}",
            font_size=42
        ).next_to(explanation, DOWN, buff=0.3)

        self.play(Write(transformation[0]))
        self.play(Write(transformation[1]))

        # Explain i*i = -1
        identity = MathTex(
            r"i^2 = -1",
            color=RED,
            font_size=36
        ).to_edge(RIGHT).shift(UP * 1.5)

        self.play(FadeIn(identity))

        # The angle becomes a negative real exponent.
        decay_text = MathTex(
            r"\frac{\pi}{2} \longrightarrow -\frac{\pi}{2}",
            color=GREEN,
            font_size=34
        ).to_edge(DOWN)

        self.play(Write(decay_text))

        self.wait(2)

        # ----------------------------------------------------
        # ACT 3: THE REAL NUMBER LINE
        # ----------------------------------------------------

        self.play(
            FadeOut(title),
            FadeOut(explanation),
            FadeOut(transformation),
            FadeOut(identity),
            FadeOut(decay_text),
            FadeOut(plane),
            FadeOut(circle),
            FadeOut(radius),
            FadeOut(moving_dot),
            FadeOut(angle_arc),
            FadeOut(angle_text),
            FadeOut(real_label),
            FadeOut(imag_label)
        )

        heading = Text(
            "THE COMPLEX BRANCHES",
            font_size=34,
            weight=BOLD
        ).to_edge(UP)

        formula = MathTex(
            r"i = e^{i(\pi/2+2\pi k)},\quad k\in\mathbb Z",
            font_size=38,
            color=YELLOW
        ).next_to(heading, DOWN)

        self.play(Write(heading), Write(formula))

        # The logarithmic coordinate u = ln(x).
        # Since x = exp(-theta), u = -theta.
        number_line = NumberLine(
            x_range=[-9, 6, 3],
            length=11,
            include_numbers=True,
            color=MUTED,
            include_tip=True
        ).shift(DOWN * 0.8)

        axis_label = MathTex(
            r"u = \ln(x) = -\theta",
            font_size=30,
            color=BLUE
        ).next_to(number_line, DOWN, buff=0.6)

        self.play(Create(number_line), Write(axis_label))

        # Branch values
        branches = [
            (1, np.exp(-5 * PI / 2), -5 * PI / 2,
             "k = 1", BLUE),

            (0, np.exp(-PI / 2), -PI / 2,
             "k = 0", GREEN),

            (-1, np.exp(3 * PI / 2), 3 * PI / 2,
             "k = -1", PURPLE)
        ]

        for k, value, u, label, color in branches:

            position = number_line.n2p(u)

            marker = Dot(
                position,
                color=color,
                radius=0.11
            )

            value_label = MathTex(
                rf"e^{{-{PI/2 + 2*PI*k:.3f}}}",
                font_size=25,
                color=color
            )

            decimal_label = DecimalNumber(
                value,
                num_decimal_places=7,
                font_size=23,
                color=color
            )

            branch_label = MathTex(
                label,
                font_size=27,
                color=color
            )

            value_label.next_to(marker, UP, buff=0.25)
            decimal_label.next_to(value_label, UP, buff=0.12)
            branch_label.next_to(marker, DOWN, buff=0.3)

            self.play(
                GrowFromCenter(marker),
                Write(value_label),
                run_time=0.8
            )

            self.play(
                FadeIn(decimal_label),
                FadeIn(branch_label)
            )

        # ----------------------------------------------------
        # FINAL GENERAL RESULT
        # ----------------------------------------------------

        conclusion = MathTex(
            r"\boxed{i^i = e^{-\pi/2-2\pi k},\quad k\in\mathbb Z}",
            font_size=38,
            color=YELLOW
        ).to_edge(DOWN).shift(UP * 1.0)

        principal = MathTex(
            r"\text{Principal value: }",
            r"e^{-\pi/2}\approx 0.2078795763",
            font_size=30
        ).next_to(conclusion, DOWN, buff=0.3)

        principal[1].set_color(GREEN)

        self.play(Write(conclusion))
        self.play(Write(principal))

        self.wait(4)
