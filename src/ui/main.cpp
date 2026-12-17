#include "ui/workbench.hpp"

#include <QApplication>
#include <QTimer>

int main(int argc,char** argv)
{
    QApplication app(argc,argv);
    app.setApplicationName("C8JH Virtual Lab");
    app.setApplicationVersion("0.1.0");
    c8jh::ui::setAppearance();
    const auto args=app.arguments();
    c8jh::ui::Workbench workbench;
    workbench.show();
    if(args.size()==3 && args[1]=="--smoke-test")
        QTimer::singleShot(0,&workbench,[&]{app.exit(workbench.smokeTest(args[2]));});
    return app.exec();
}
