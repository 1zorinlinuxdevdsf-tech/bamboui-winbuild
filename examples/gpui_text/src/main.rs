// Copyright 2026 BamboUI Contributors
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
//
// SPDX-License-Identifier: Apache-2.0

use std::borrow::Cow;
use std::fs;
use std::path::PathBuf;
use std::time::Instant;

use anyhow::Result;
use gpui::{
    AnyElement, App, Application, AssetSource, Bounds, Context, FontWeight, ObjectFit, Render,
    SharedString, TitlebarOptions, Window, WindowBounds, WindowOptions, div, img, prelude::*, px,
    relative, rgb, size, svg,
};

const BG: u32 = 0x0b0b0b;
const SURFACE: u32 = 0x151515;
const SURFACE_ALT: u32 = 0x202020;
const FG: u32 = 0xf5f5f5;
const MUTED: u32 = 0x9e9e9e;
const BORDER: u32 = 0x333333;
const WHITE: u32 = 0xffffff;
const BLACK: u32 = 0x0b0b0b;

struct Assets {
    base: PathBuf,
}

impl AssetSource for Assets {
    fn load(&self, path: &str) -> Result<Option<Cow<'static, [u8]>>> {
        fs::read(self.base.join(path))
            .map(|data| Some(Cow::Owned(data)))
            .map_err(Into::into)
    }

    fn list(&self, path: &str) -> Result<Vec<SharedString>> {
        fs::read_dir(self.base.join(path))
            .map(|entries| {
                entries
                    .filter_map(|entry| entry.ok())
                    .filter_map(|entry| entry.file_name().into_string().ok())
                    .map(SharedString::from)
                    .collect()
            })
            .map_err(Into::into)
    }
}

#[derive(Clone, Copy)]
struct Btn {
    label: &'static str,
    height: f32,
    bg: Option<u32>,
    border: u32,
    border_color: u32,
    radius: f32,
    text_color: u32,
    font_size: f32,
    pad_x: f32,
    width: Option<f32>,
    hover_bg: Option<u32>,
    hover_text_color: Option<u32>,
}

impl Default for Btn {
    fn default() -> Self {
        Self {
            label: "",
            height: 40.0,
            bg: Some(SURFACE_ALT),
            border: 1,
            border_color: BORDER,
            radius: 8.0,
            text_color: FG,
            font_size: 13.0,
            pad_x: 12.0,
            width: None,
            hover_bg: None,
            hover_text_color: None,
        }
    }
}

fn button(b: Btn) -> impl IntoElement {
    let mut d = div()
        .flex()
        .items_center()
        .justify_center()
        .px(px(b.pad_x))
        .text_size(px(b.font_size))
        .text_color(rgb(b.text_color))
        .rounded(px(b.radius));

    if b.height > 0.0 {
        d = d.h(px(b.height));
    }
    if let Some(bg) = b.bg {
        d = d.bg(rgb(bg));
    }
    if let Some(width) = b.width {
        d = d.w(px(width));
    }
    match b.border {
        1 => d = d.border_1().border_color(rgb(b.border_color)),
        2 => d = d.border_2().border_color(rgb(b.border_color)),
        3 => d = d.border_3().border_color(rgb(b.border_color)),
        _ => {}
    }
    if b.radius >= 100.0 {
        d = d.rounded_full();
    }
    if let Some(hover) = b.hover_bg {
        let hover_text = b.hover_text_color;
        d = d.hover(move |this| {
            let this = this.bg(rgb(hover));
            if let Some(color) = hover_text {
                this.text_color(rgb(color))
            } else {
                this
            }
        });
    }
    d.child(b.label)
}

fn label(value: impl Into<SharedString>, size: f32, color: u32) -> impl IntoElement {
    div()
        .text_size(px(size))
        .text_color(rgb(color))
        .child(value)
}

fn caption(value: &'static str) -> impl IntoElement {
    label(value, 11.0, MUTED)
}

fn field(
    value: &'static str,
    placeholder: bool,
    height: f32,
    radius: f32,
    border: u32,
    border_color: u32,
    bg: u32,
    disabled: bool,
) -> impl IntoElement {
    let mut d = div()
        .w(px(460.0))
        .h(px(height))
        .p(px(10.0))
        .flex()
        .items_center()
        .bg(rgb(bg))
        .text_size(px(15.0))
        .text_color(rgb(if disabled {
            0x666666
        } else if placeholder {
            MUTED
        } else {
            FG
        }))
        .rounded(px(radius));

    if border > 0 {
        d = d.border_1().border_color(rgb(border_color));
    }
    d.child(value)
}

fn multiline(
    value: &'static str,
    height: f32,
    placeholder: bool,
    disabled: bool,
) -> impl IntoElement {
    let mut d = div()
        .w(px(460.0))
        .h(px(height))
        .p(px(10.0))
        .flex()
        .items_start()
        .bg(rgb(if disabled { 0x101010 } else { SURFACE }))
        .border_1()
        .border_color(rgb(BORDER))
        .rounded(px(6.0))
        .text_size(px(15.0))
        .text_color(rgb(if disabled {
            0x666666
        } else if placeholder {
            MUTED
        } else {
            FG
        }));

    if placeholder {
        d = d.text_color(rgb(MUTED));
    }
    d.child(value)
}

fn action_row(children: Vec<AnyElement>) -> impl IntoElement {
    div().flex().gap_2().justify_center().children(children)
}

fn action_section(title: &'static str, rows: Vec<AnyElement>) -> impl IntoElement {
    div()
        .flex()
        .flex_col()
        .gap_2()
        .w(px(460.0))
        .pt(px(8.0))
        .child(
            div()
                .text_size(px(11.0))
                .text_color(rgb(MUTED))
                .font_weight(FontWeight::SEMIBOLD)
                .child(title),
        )
        .children(rows)
}

fn pane(title: &'static str, note: &'static str) -> impl IntoElement {
    div()
        .flex()
        .flex_col()
        .flex_1()
        .gap_1()
        .p(px(14.0))
        .bg(rgb(0x1b1b1b))
        .border_1()
        .border_color(rgb(0x666666))
        .overflow_hidden()
        .child(
            div()
                .text_size(px(13.0))
                .text_color(rgb(FG))
                .font_weight(FontWeight::SEMIBOLD)
                .child(title),
        )
        .child(label(note, 10.5, MUTED))
}

fn image_card(
    path: &'static str,
    fit: ObjectFit,
    border: bool,
    radius: f32,
    opacity: f32,
) -> impl IntoElement {
    let mut d = div()
        .w(px(149.0))
        .h(px(160.0))
        .bg(rgb(0x0a0a0a))
        .rounded(px(radius))
        .overflow_hidden()
        .opacity(opacity)
        .child(img(path).size_full().object_fit(fit));

    if border {
        d = d.border_1().border_color(rgb(0x555555));
    }
    d
}

fn icon_box(path: &'static str) -> impl IntoElement {
    div()
        .p_2()
        .rounded_lg()
        .bg(rgb(SURFACE_ALT))
        .border_1()
        .border_color(rgb(BORDER))
        .child(svg().path(path).size(px(20.0)).text_color(rgb(FG)))
}

fn slider(width: f32, fraction: f32, cube: bool) -> impl IntoElement {
    let thumb = if cube { 14.0 } else { 16.0 };
    let radius = if cube { 4.0 } else { 999.0 };
    let track = 4.0;
    let x = (width - thumb) * fraction;

    div()
        .relative()
        .w(px(width))
        .h(px(thumb + 8.0))
        .child(
            div()
                .absolute()
                .left(px(0.0))
                .top(px((thumb + 8.0 - track) / 2.0))
                .w_full()
                .h(px(track))
                .bg(rgb(BORDER))
                .rounded_full(),
        )
        .child(
            div()
                .absolute()
                .left(px(0.0))
                .top(px((thumb + 8.0 - track) / 2.0))
                .w(px(width * fraction))
                .h(px(track))
                .bg(rgb(FG))
                .rounded_full(),
        )
        .child(
            div()
                .absolute()
                .left(px(x))
                .top(px(4.0))
                .size(px(thumb))
                .bg(rgb(FG))
                .rounded(px(radius)),
        )
}

fn action_row_of(buttons: Vec<Btn>) -> AnyElement {
    action_row(
        buttons
            .into_iter()
            .map(|b| button(b).into_any_element())
            .collect(),
    )
    .into_any_element()
}

struct Root {
    started: Instant,
    reported: bool,
}

impl Render for Root {
    fn render(&mut self, _window: &mut Window, _cx: &mut Context<Self>) -> impl IntoElement {
        if !self.reported {
            self.reported = true;
            eprintln!(
                "GPUI_FIRST_FRAME_MS={:.1}",
                self.started.elapsed().as_secs_f64() * 1000.0
            );
        }

        let mut rows: Vec<AnyElement> = Vec::new();

        rows.push(action_row_of(vec![
            Btn {
                label: "Sin borde",
                height: 32.0,
                bg: Some(SURFACE_ALT),
                border: 0,
                ..Default::default()
            },
            Btn {
                label: "Borde 1",
                height: 32.0,
                ..Default::default()
            },
            Btn {
                label: "Borde 2",
                height: 32.0,
                border: 2,
                border_color: WHITE,
                ..Default::default()
            },
        ]));
        rows.push(action_row_of(vec![
            Btn {
                label: "Borde 3",
                height: 32.0,
                border: 3,
                border_color: WHITE,
                radius: 12.0,
                ..Default::default()
            },
            Btn {
                label: "Fantasma",
                height: 32.0,
                bg: None,
                border: 0,
                hover_bg: Some(0x242424),
                ..Default::default()
            },
            Btn {
                label: "Outline",
                height: 32.0,
                bg: None,
                border_color: WHITE,
                ..Default::default()
            },
        ]));

        rows.push(action_row_of(vec![
            Btn {
                label: "Cuadrado",
                height: 32.0,
                radius: 0.0,
                ..Default::default()
            },
            Btn {
                label: "Redondeado",
                height: 32.0,
                ..Default::default()
            },
            Btn {
                label: "Píldora",
                height: 32.0,
                radius: 999.0,
                ..Default::default()
            },
            Btn {
                label: "Cápsula",
                radius: 999.0,
                pad_x: 14.0,
                ..Default::default()
            },
            Btn {
                label: "Énfasis",
                height: 32.0,
                bg: Some(FG),
                border: 0,
                text_color: BLACK,
                hover_bg: Some(0xd4d4d4),
                radius: 6.0,
                ..Default::default()
            },
        ]));
        rows.push(action_row_of(vec![
            Btn {
                label: "Redondeado sin borde",
                height: 32.0,
                border: 0,
                ..Default::default()
            },
            Btn {
                label: "Píldora sin borde",
                height: 32.0,
                border: 0,
                radius: 999.0,
                ..Default::default()
            },
            Btn {
                label: "Cápsula sin borde",
                border: 0,
                pad_x: 18.0,
                radius: 999.0,
                ..Default::default()
            },
        ]));

        rows.push(action_row_of(vec![
            Btn {
                label: "Normal",
                ..Default::default()
            },
            Btn {
                label: "Compacto",
                height: 32.0,
                ..Default::default()
            },
            Btn {
                label: "24 px",
                height: 24.0,
                ..Default::default()
            },
            Btn {
                label: "Natural",
                height: 0.0,
                ..Default::default()
            },
        ]));
        rows.push(action_row_of(vec![
            Btn {
                label: "Fijo 120",
                height: 32.0,
                width: Some(120.0),
                ..Default::default()
            },
            Btn {
                label: "Ancho 180",
                height: 40.0,
                width: Some(180.0),
                pad_x: 24.0,
                ..Default::default()
            },
            Btn {
                label: "Aire 28",
                height: 40.0,
                pad_x: 28.0,
                ..Default::default()
            },
        ]));
        rows.push(action_row_of(vec![Btn {
            label: "Radio tema",
            height: 32.0,
            ..Default::default()
        }]));

        rows.push(action_row_of(vec![
            Btn {
                label: "Izquierda",
                height: 32.0,
                width: Some(120.0),
                ..Default::default()
            },
            Btn {
                label: "Derecha",
                height: 32.0,
                width: Some(120.0),
                ..Default::default()
            },
            Btn {
                label: "Arriba",
                height: 44.0,
                width: Some(84.0),
                ..Default::default()
            },
            Btn {
                label: "Abajo",
                height: 44.0,
                width: Some(84.0),
                ..Default::default()
            },
        ]));
        rows.push(action_row_of(vec![
            Btn {
                label: "Texto 17",
                height: 32.0,
                font_size: 17.0,
                ..Default::default()
            },
            Btn {
                label: "Texto 13",
                height: 32.0,
                font_size: 13.0,
                ..Default::default()
            },
            Btn {
                label: "Bold 15",
                height: 32.0,
                font_size: 15.0,
                ..Default::default()
            },
            Btn {
                label: "Medium 15",
                height: 32.0,
                font_size: 15.0,
                ..Default::default()
            },
        ]));
        rows.push(action_row_of(vec![
            Btn {
                label: "Hover custom",
                height: 32.0,
                hover_bg: Some(FG),
                hover_text_color: Some(BLACK),
                border_color: 0x555555,
                ..Default::default()
            },
            Btn {
                label: "Sin hover",
                height: 32.0,
                border_color: 0x555555,
                ..Default::default()
            },
            Btn {
                label: "Primary",
                height: 32.0,
                bg: Some(FG),
                border: 0,
                text_color: BLACK,
                ..Default::default()
            },
            Btn {
                label: "Danger",
                height: 32.0,
                bg: Some(0xd4d4d4),
                border: 0,
                text_color: BLACK,
                ..Default::default()
            },
            Btn {
                label: "Success",
                height: 32.0,
                bg: Some(WHITE),
                border: 0,
                text_color: BLACK,
                ..Default::default()
            },
        ]));

        let mut row_iter = rows.into_iter();
        let border_rows: Vec<AnyElement> = row_iter.by_ref().take(2).collect();
        let shape_rows: Vec<AnyElement> = row_iter.by_ref().take(2).collect();
        let size_rows: Vec<AnyElement> = row_iter.by_ref().take(3).collect();
        let type_rows: Vec<AnyElement> = row_iter.by_ref().take(2).collect();
        let hover_rows: Vec<AnyElement> = row_iter.by_ref().take(1).collect();

        div()
            .id("root-scroll")
            .size_full()
            .overflow_y_scroll()
            .bg(rgb(BG))
            .text_color(rgb(FG))
            .font_family("Inter")
            .child(
                div()
                    .flex()
                    .flex_col()
                    .items_center()
                    .gap_3()
                    .p_8()
                    .w_full()
                    .child(
                        div()
                            .text_size(px(38.0))
                            .font_weight(FontWeight::BOLD)
                            .text_center()
                            .child("BamboUI"),
                    )
                    .child(
                        div()
                            .flex()
                            .flex_col()
                            .items_center()
                            .gap_1()
                            .text_center()
                            .text_size(px(15.0))
                            .text_color(rgb(MUTED))
                            .line_height(relative(1.6))
                            .child("Markdown inline en un solo string:")
                            .child(
                                div()
                                    .flex()
                                    .flex_wrap()
                                    .justify_center()
                                    .gap_1()
                                    .child("negrita,")
                                    .child("cursiva,")
                                    .child("ambas,")
                                    .child("tachado"),
                            )
                            .child(
                                div()
                                    .flex()
                                    .flex_wrap()
                                    .justify_center()
                                    .gap_1()
                                    .child(
                                        div()
                                            .px(px(4.0))
                                            .rounded(px(3.0))
                                            .bg(rgb(SURFACE_ALT))
                                            .font_family("monospace")
                                            .child("código"),
                                    )
                                    .child("y")
                                    .child(
                                        div().underline().text_color(rgb(FG)).child("un enlace"),
                                    ),
                            ),
                    )
                    .child(
                        div()
                            .flex()
                            .justify_center()
                            .gap_3()
                            .pt_1()
                            .child(icon_box("icons/home.svg"))
                            .child(icon_box("icons/folder.svg"))
                            .child(icon_box("icons/search.svg"))
                            .child(icon_box("icons/person.svg"))
                            .child(icon_box("icons/heart.svg"))
                            .child(icon_box("icons/check.svg")),
                    )
                    .child(
                        div().flex().justify_center().child(
                            div()
                                .flex()
                                .flex_col()
                                .gap_2()
                                .w(px(460.0))
                                .child(caption(
                                    "ImageContainer · PNG / JPEG / WebP · cover, contain, cover",
                                ))
                                .child(
                                    div()
                                        .flex()
                                        .gap_1()
                                        .child(image_card(
                                            "images/bamboo-garden.png",
                                            ObjectFit::Cover,
                                            true,
                                            12.0,
                                            1.0,
                                        ))
                                        .child(image_card(
                                            "images/bamboo-garden.jpg",
                                            ObjectFit::Contain,
                                            false,
                                            12.0,
                                            1.0,
                                        ))
                                        .child(image_card(
                                            "images/bamboo-garden.webp",
                                            ObjectFit::Cover,
                                            true,
                                            0.0,
                                            0.94,
                                        )),
                                ),
                        ),
                    )
                    .child(
                        div()
                            .flex()
                            .flex_col()
                            .gap_2()
                            .w(px(460.0))
                            .pt_1()
                            .child(caption("GIF Viewer · 24 frames · paneo animado"))
                            .child(
                                div()
                                    .w(px(460.0))
                                    .h(px(140.0))
                                    .bg(rgb(0x0a0a0a))
                                    .rounded(px(14.0))
                                    .border_1()
                                    .border_color(rgb(0x555555))
                                    .overflow_hidden()
                                    .child(
                                        img("images/bamboo-garden.gif")
                                            .size_full()
                                            .object_fit(ObjectFit::Cover),
                                    ),
                            ),
                    )
                    .child(
                        div()
                            .flex()
                            .flex_col()
                            .gap_2()
                            .w(px(460.0))
                            .child(field(
                                "Escribe tu nombre…",
                                true,
                                40.0,
                                6.0,
                                1,
                                BORDER,
                                SURFACE,
                                false,
                            ))
                            .child(field(
                                "Radio 0 + borde blanco",
                                false,
                                40.0,
                                0.0,
                                2,
                                WHITE,
                                SURFACE,
                                false,
                            ))
                            .child(field(
                                "Sin borde · Ctrl+A off",
                                false,
                                40.0,
                                6.0,
                                0,
                                BORDER,
                                0x161616,
                                false,
                            ))
                            .child(caption(
                                "Multiline Input · scroll compartido · resize abajo-derecha",
                            ))
                            .child(multiline(
                                "Escribe un mensaje…\nEnter crea otra línea.",
                                124.0,
                                true,
                                false,
                            ))
                            .child(multiline("Multilínea deshabilitado", 72.0, false, true))
                            .child(label("Volumen: 40", 13.0, FG))
                            .child(
                                div()
                                    .flex()
                                    .items_center()
                                    .gap_3()
                                    .w(px(460.0))
                                    .child(slider(288.0, 0.4, false))
                                    .child(slider(160.0, 0.4, true)),
                            ),
                    )
                    .child(
                        div()
                            .flex()
                            .flex_col()
                            .gap_2()
                            .w(px(460.0))
                            .pt_2()
                            .child(action_section("Borde y superficie", border_rows))
                            .child(action_section("Forma y énfasis", shape_rows))
                            .child(action_section("Tamaño y densidad", size_rows))
                            .child(action_section("Alineación y tipografía", type_rows))
                            .child(action_section("Hover", hover_rows)),
                    )
                    .child(
                        div()
                            .flex()
                            .flex_col()
                            .gap_2()
                            .p_3()
                            .w(px(460.0))
                            .bg(rgb(0x0f0f0f))
                            .border_1()
                            .border_color(rgb(0x3a3a3a))
                            .rounded(px(14.0))
                            .child(field(
                                "Dentro del container",
                                false,
                                40.0,
                                6.0,
                                1,
                                BORDER,
                                SURFACE,
                                false,
                            ))
                            .child(label("Scroll interno · thumb 3 → 7 px", 11.0, FG))
                            .child(
                                div()
                                    .w(px(220.0))
                                    .h(px(82.0))
                                    .p_2()
                                    .flex()
                                    .flex_col()
                                    .gap_1()
                                    .overflow_hidden()
                                    .bg(rgb(0x111111))
                                    .border_1()
                                    .border_color(rgb(0x2a2a2a))
                                    .rounded(px(6.0))
                                    .child(label("Fila 1 · contenido que no cabe", 12.0, FG))
                                    .child(label("Fila 2 · contenido que no cabe", 12.0, FG))
                                    .child(label("Fila 3 · contenido que no cabe", 12.0, FG))
                                    .child(label("Fila 4 · contenido que no cabe", 12.0, FG))
                                    .child(label("Fila 5 · contenido que no cabe", 12.0, FG)),
                            )
                            .child(
                                div()
                                    .flex()
                                    .gap_2()
                                    .p_2()
                                    .w_full()
                                    .bg(rgb(0x1a1a1a))
                                    .rounded(px(8.0))
                                    .child(button(Btn {
                                        label: "Pasa el ratón",
                                        height: 32.0,
                                        ..Default::default()
                                    }))
                                    .child(button(Btn {
                                        label: "Tooltip ancho",
                                        height: 32.0,
                                        ..Default::default()
                                    }))
                                    .child(button(Btn {
                                        label: "Cápsula",
                                        height: 32.0,
                                        radius: 999.0,
                                        ..Default::default()
                                    })),
                            ),
                    )
                    .child(caption(
                        "Resize · horizontal · una raya · paneles sin borde",
                    ))
                    .child(
                        div()
                            .flex()
                            .gap_1()
                            .w(px(460.0))
                            .h(px(150.0))
                            .child(pane("Panel A", "Contenedor independiente"))
                            .child(
                                div()
                                    .w(px(8.0))
                                    .h_full()
                                    .flex()
                                    .items_center()
                                    .justify_center()
                                    .child(div().w(px(1.0)).h(px(30.0)).bg(rgb(WHITE))),
                            )
                            .child(pane("Panel B", "Arrastra la raya central")),
                    )
                    .child(caption(
                        "Resize · vertical · tres puntos · paneles sin borde",
                    ))
                    .child(
                        div()
                            .flex()
                            .flex_col()
                            .gap_1()
                            .w(px(460.0))
                            .h(px(168.0))
                            .child(pane("Panel superior", "Contenedor A"))
                            .child(
                                div()
                                    .w_full()
                                    .h(px(8.0))
                                    .flex()
                                    .items_center()
                                    .justify_center()
                                    .gap_1()
                                    .child(div().size(px(2.0)).bg(rgb(WHITE)).rounded_full())
                                    .child(div().size(px(2.0)).bg(rgb(WHITE)).rounded_full())
                                    .child(div().size(px(2.0)).bg(rgb(WHITE)).rounded_full()),
                            )
                            .child(pane("Panel inferior", "Contenedor B")),
                    )
                    .child(caption(
                        "Resize · horizontal · cápsula corta · paneles sin borde",
                    ))
                    .child(
                        div()
                            .flex()
                            .gap_1()
                            .w(px(460.0))
                            .h(px(116.0))
                            .child(pane("Panel A", "Asa cápsula centrada"))
                            .child(
                                div()
                                    .w(px(8.0))
                                    .h_full()
                                    .flex()
                                    .items_center()
                                    .justify_center()
                                    .child(
                                        div().w(px(3.0)).h(px(32.0)).bg(rgb(WHITE)).rounded_full(),
                                    ),
                            )
                            .child(pane("Panel B", "Misma proporción persistente")),
                    ),
            )
    }
}

fn main() {
    let started = Instant::now();
    let manifest_dir = PathBuf::from(env!("CARGO_MANIFEST_DIR"));

    Application::new()
        .with_assets(Assets {
            base: manifest_dir.join("assets"),
        })
        .run(move |cx: &mut App| {
            let bounds = Bounds::centered(None, size(px(900.0), px(600.0)), cx);
            cx.open_window(
                WindowOptions {
                    window_bounds: Some(WindowBounds::Windowed(bounds)),
                    focus: true,
                    titlebar: Some(TitlebarOptions {
                        title: Some("BamboUI · text + input · GPUI".into()),
                        ..Default::default()
                    }),
                    ..Default::default()
                },
                move |_, cx| {
                    cx.new(|_| Root {
                        started,
                        reported: false,
                    })
                },
            )
            .unwrap();
            eprintln!(
                "GPUI_WINDOW_MS={:.1}",
                started.elapsed().as_secs_f64() * 1000.0
            );
            cx.activate(true);
        });
}
