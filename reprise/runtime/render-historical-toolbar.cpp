// Reprise toolbar artwork geometry from 9362e6e63b, ToolPanel.qml (GPL-3.0-only).
#include <QGuiApplication>
#include <QImage>
#include <QPainter>
#include <QPainterPath>
#include <QRawFont>
#include <algorithm>
#include <cmath>

static QPainterPath outline(const QRawFont& font, char16_t cp)
{
    const auto ids=font.glyphIndexesForString(QString(QChar(cp)));
    return ids.size() == 1 && ids.first() ? font.pathForGlyph(ids.first()) : QPainterPath{};
}
static bool mark(QPainter& p,const QRawFont& font,char16_t cp,double w,double h,
                 double dx=0, double dy=0, bool stem=false)
{
    auto path=outline(font,cp);
    const auto b=path.boundingRect();
    if (b.isEmpty()) return false;
    const auto fit=std::min(w/b.width(),h/b.height());
    const auto scale=std::max(1.0,stem?std::round(32*fit):std::floor(32*fit))/32;
    const auto g=QTransform::fromScale(scale,scale).map(path);
    const auto r=g.boundingRect();
    p.fillPath(stem?g.translated(24-r.right(),3.5-r.top()):g.translated(22+dx-r.center().x(),14+dy-r.center().y()),Qt::white);
    return true;
}
static void staff(QPainter& p)
{
    p.setPen(QPen(QColor(255,255,255,120),0.65));
    for(int y=6;y<=22;y+=4) p.drawLine(QPointF(10,y),QPointF(34,y));
}
int main(int argc,char** argv)
{
    QGuiApplication app(argc,argv);
    if(app.arguments().size()!=4) return 1;
    const auto a=app.arguments();
    QRawFont leland(a[1],32), icons(a[2],32);
    if(!leland.isValid()||!icons.isValid()) return 2;
    const QStringList names{"clef","meter","key","speed","smart-shape","articulations","expressions","repeats"};
    for (int i=0;i<names.size();++i) {
        // The four historical marks need a wider alpha canvas; the fermata
        // otherwise hits the right edge of the tight square crop.
        const bool widerArticulationMask = i == 5;
        const int canvasSize = widerArticulationMask ? 62 : 56;
        QImage img(canvasSize,canvasSize,QImage::Format_ARGB32_Premultiplied);
        img.fill(Qt::transparent);
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing);
        p.scale(2,2);
        p.translate(widerArticulationMask ? -7.5 : -8, widerArticulationMask ? 1.5 : 0);
        bool ok=true;
        switch(i) {
        case 0:
            staff(p); ok=mark(p,leland,0xe050,14,24,-6,1.5); break;
        case 1:
            ok=mark(p,leland,0xe084,11,10,0,-5.2) && mark(p,leland,0xe084,11,10,0,5.2); break;
        case 2:
            ok=mark(p,leland,0xe260,8,17,-4,0.4) && mark(p,leland,0xe262,8,17,4,-0.5); break;
        case 3: {
            ok=mark(p,icons,0xf368,28,21,0,0,true);
            QPainterPath bolt;
            bolt.moveTo(23.25,3.7); bolt.lineTo(29.2,3.7); bolt.lineTo(27.4,8.1);
            bolt.lineTo(31.5,8.1); bolt.lineTo(25.8,16.7); bolt.lineTo(26.9,10.15);
            bolt.lineTo(23.25,10.15); bolt.closeSubpath();
            p.fillPath(bolt,Qt::white); break;
        }
        case 4: {
            p.setPen(QPen(Qt::white,1.5));
            QPainterPath curve; curve.moveTo(12,17.5); curve.cubicTo(17.5,9.1,26.1,6.3,32,13);
            p.drawPath(curve); p.setPen(QPen(Qt::white,1.05));
            p.drawRect(QRectF(9.2,17.5,3.1,3.1)); p.drawRect(QRectF(31.8,12.4,3.1,3.1)); break;
        }
        case 5:
            ok=mark(p,leland,0xe4a2,5,5,-8,-6.5) && mark(p,leland,0xe4a4,11,3,8,-6.5)
            && mark(p,leland,0xe4ac,11,9,-8,6) && mark(p,leland,0xe4c0,14,9,8,6); break;
        case 6:
            ok=mark(p,leland,0xe52f,21,18); break;
        case 7:
            staff(p); p.fillRect(QRectF(29.8,6,0.9,16),Qt::white);
            p.fillRect(QRectF(31.8,6,2.2,16),Qt::white);
            p.setPen(Qt::NoPen); p.setBrush(Qt::white);
            p.drawEllipse(QRectF(25.5,10,2,2)); p.drawEllipse(QRectF(25.5,14,2,2)); break;
        }
        p.end();
        if(!ok||!img.save(a[3]+"/toolbar-"+names[i]+".png")) return 3+i;
    }
}
