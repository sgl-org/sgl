#
# MIT License
#
# Copyright(c) 2023-present All contributors of SGL
# Document reference link: https://sgl-docs.readthedocs.io
#
# Permission is hereby granted, free of charge, to any person obtaining a copy
# of this software and associated documentation files (the "Software"), to deal
# in the Software without restriction, including without limitation the rights
# to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
# copies of the Software, and to permit persons to whom the Software is
# furnished to do so, subject to the following conditions:
# The above copyright notice and this permission notice shall be included in all
# copies or substantial portions of the Software.
# THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
# IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
# FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
# AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
# LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
# OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
# SOFTWARE.
#

set(SGL_SOURCE
    ${SGL_SOURCE}
    ${CMAKE_CURRENT_LIST_DIR}/line/sgl_line.c
    ${CMAKE_CURRENT_LIST_DIR}/rect/sgl_rect.c
    ${CMAKE_CURRENT_LIST_DIR}/rect_ext/sgl_rect_ext.c
    ${CMAKE_CURRENT_LIST_DIR}/circle/sgl_circle.c
    ${CMAKE_CURRENT_LIST_DIR}/ring/sgl_ring.c
    ${CMAKE_CURRENT_LIST_DIR}/arc/sgl_arc.c
    ${CMAKE_CURRENT_LIST_DIR}/arc_label/sgl_arc_label.c
    ${CMAKE_CURRENT_LIST_DIR}/button/sgl_button.c
    ${CMAKE_CURRENT_LIST_DIR}/slider/sgl_slider.c
    ${CMAKE_CURRENT_LIST_DIR}/progress/sgl_progress.c
    ${CMAKE_CURRENT_LIST_DIR}/label/sgl_label.c
    ${CMAKE_CURRENT_LIST_DIR}/slimlabel/sgl_slimlabel.c
    ${CMAKE_CURRENT_LIST_DIR}/label_ext/sgl_label_ext.c
    ${CMAKE_CURRENT_LIST_DIR}/switch/sgl_switch.c
    ${CMAKE_CURRENT_LIST_DIR}/msgbox/sgl_msgbox.c
    ${CMAKE_CURRENT_LIST_DIR}/toast/sgl_toast.c
    ${CMAKE_CURRENT_LIST_DIR}/digitalclock/sgl_digitalclock.c
    ${CMAKE_CURRENT_LIST_DIR}/textline/sgl_textline.c
    ${CMAKE_CURRENT_LIST_DIR}/textbox/sgl_textbox.c
    ${CMAKE_CURRENT_LIST_DIR}/textedit/sgl_textedit.c
    ${CMAKE_CURRENT_LIST_DIR}/checkbox/sgl_checkbox.c
    ${CMAKE_CURRENT_LIST_DIR}/icon/sgl_icon.c
    ${CMAKE_CURRENT_LIST_DIR}/numberkbd/sgl_numberkbd.c
    ${CMAKE_CURRENT_LIST_DIR}/keyboard/sgl_keyboard.c
    ${CMAKE_CURRENT_LIST_DIR}/led/sgl_led.c
    ${CMAKE_CURRENT_LIST_DIR}/2dball/sgl_2dball.c
    ${CMAKE_CURRENT_LIST_DIR}/unzip_image/sgl_unzip_image.c
    ${CMAKE_CURRENT_LIST_DIR}/dropdown/sgl_dropdown.c
    ${CMAKE_CURRENT_LIST_DIR}/scope/sgl_scope.c
    ${CMAKE_CURRENT_LIST_DIR}/polygon/sgl_polygon.c
    ${CMAKE_CURRENT_LIST_DIR}/box/sgl_box.c
    ${CMAKE_CURRENT_LIST_DIR}/scrollview/sgl_scrollview.c
    ${CMAKE_CURRENT_LIST_DIR}/tabview/sgl_tabview.c
    ${CMAKE_CURRENT_LIST_DIR}/canvas/sgl_canvas.c
    ${CMAKE_CURRENT_LIST_DIR}/bar/sgl_bar.c
    ${CMAKE_CURRENT_LIST_DIR}/chart/piechart/sgl_piechart.c
    ${CMAKE_CURRENT_LIST_DIR}/chart/linechart/sgl_linechart.c
    ${CMAKE_CURRENT_LIST_DIR}/chart/barchart/sgl_barchart.c
    ${CMAKE_CURRENT_LIST_DIR}/win/sgl_win.c
    ${CMAKE_CURRENT_LIST_DIR}/winslate/sgl_winslate.c
    ${CMAKE_CURRENT_LIST_DIR}/textlist/sgl_textlist.c
    ${CMAKE_CURRENT_LIST_DIR}/viewlist/sgl_viewlist.c
    ${CMAKE_CURRENT_LIST_DIR}/qrcode/qrcode.c
    ${CMAKE_CURRENT_LIST_DIR}/qrcode/sgl_qrcode.c
    ${CMAKE_CURRENT_LIST_DIR}/spectrum/sgl_spectrum.c
    ${CMAKE_CURRENT_LIST_DIR}/gauge/sgl_gauge.c
    ${CMAKE_CURRENT_LIST_DIR}/sprite/sgl_sprite.c
    ${CMAKE_CURRENT_LIST_DIR}/filebrowser/sgl_filebrowser.c
    ${CMAKE_CURRENT_LIST_DIR}/explorer/sgl_explorer.c
    ${CMAKE_CURRENT_LIST_DIR}/menu/sgl_menu.c
    ${CMAKE_CURRENT_LIST_DIR}/coverflow/sgl_coverflow.c
    ${CMAKE_CURRENT_LIST_DIR}/calendar/sgl_calendar.c
    ${CMAKE_CURRENT_LIST_DIR}/avi/sgl_avi.c
    ${CMAKE_CURRENT_LIST_DIR}/img/sgl_img.c
    ${CMAKE_CURRENT_LIST_DIR}/img_ext/sgl_img_ext.c
    ${CMAKE_CURRENT_LIST_DIR}/span/sgl_span.c
    ${CMAKE_CURRENT_LIST_DIR}/analogclock/sgl_analogclock.c
    ${CMAKE_CURRENT_LIST_DIR}/battery/sgl_battery.c
    ${CMAKE_CURRENT_LIST_DIR}/charge/sgl_charge.c
    ${CMAKE_CURRENT_LIST_DIR}/statusbar/sgl_statusbar.c
    ${CMAKE_CURRENT_LIST_DIR}/roller/sgl_roller.c
    ${CMAKE_CURRENT_LIST_DIR}/spinner/sgl_spinner.c
    ${CMAKE_CURRENT_LIST_DIR}/stepper/sgl_stepper.c
    ${CMAKE_CURRENT_LIST_DIR}/curve/sgl_curve.c
    ${CMAKE_CURRENT_LIST_DIR}/filedialog/sgl_filedialog.c
    ${CMAKE_CURRENT_LIST_DIR}/launcher/sgl_launcher.c
    ${CMAKE_CURRENT_LIST_DIR}/gifdec/sgl_gifdec.c
    ${CMAKE_CURRENT_LIST_DIR}/gif/sgl_gif.c
    ${CMAKE_CURRENT_LIST_DIR}/barcode/sgl_barcode.c
    ${CMAKE_CURRENT_LIST_DIR}/table/sgl_table.c
    ${CMAKE_CURRENT_LIST_DIR}/scale/sgl_scale.c
)
