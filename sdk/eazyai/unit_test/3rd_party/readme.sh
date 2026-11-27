# Steps to get & compile lua library
# Please execute following cmds under path ambarella/packages/eazyai/unit_test/3rd_party
wget https://www.lua.org/ftp/lua-5.4.4.tar.gz
tar -xzf lua-5.4.4.tar.gz
cd  lua-5.4.4
make MYCFLAGS="-fPIC"
cd -

# The compilation takes only a few moments and produces three files in the src directory:
# lua (the interpreter), luac (the compiler), and liblua.a (the library).
# For more information please refer to https://www.lua.org/ or eazyai/unit_test/3rd_party/lua-5.4.4/doc/readme.html

# Steps to get Eigen library
wget https://gitlab.com/libeigen/eigen/-/archive/3.4.0/eigen-3.4.0.zip
unzip eigen-3.4.0.zip
# For more information, please refer to https://eigen.tuxfamily.org/dox/GettingStarted.html
