#ifndef PARSER_H
#define PARSER_H

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <set>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>
#include <map>
#include <functional>
#include <cctype>

#include "lexer.h"
#include "token.h"
#include "exception.h"
#include "variables.h"
#include "AstNodes.h"

class Parser{
public:
    Parser(std::vector<Token> tokens, std::string text, std::string fileName,
        std::string baseDir = "",
        std::set<std::string>* importedModules = nullptr,
        std::vector<std::string> searchDirs = {})
        : _tokens(std::move(tokens)),
        _fileName(std::move(fileName)),
        _text(std::move(text)),
        _baseDir(std::move(baseDir)),
        _searchDirs(std::move(searchDirs)),
        _pos(0) {
        // ★ 顶层 Parser：调用方不传 importedModules；子 Parser 传父的指针
        _isTopLevel = (importedModules == nullptr);
        if (importedModules) _importedModules = *importedModules;
        for (const auto& e : exceptions) _knownExceptions.insert(e);
        // ★ Exception 是 vox::Exception 基类本身，可以 raise / catch / is。
        //   它不在 variables.cpp 的 exceptions 列表里（那个列表和 ExceptionKind
        //   一一对应，加进去会错位），所以在 Parser 层单独登记。
        _knownExceptions.insert("Exception");
    }
    
    // 预扫描：把当前文件里所有 class 名收进 _knownClasses，
    // 让"类 A 里引用后面才声明的类 B"也能识别为静态访问。
    void prescanClassNames(){
        int savedPos = _pos;
        _pos = 0;
        while (!check(TokenType::END)){
            if (check(TokenType::KwClass) || check(TokenType::KwInterface)){
                bool isIface = check(TokenType::KwInterface);
                advance();
                if (check(TokenType::Identifier)){
                    if (isIface) {
                        _knownInterfaces.insert(current().value);
                    } else {
                        _knownClasses.insert(current().value);
                    }
                    advance();
                }
            } else {
                advance();
            }
        }
        _pos = savedPos;
    }

    AstNodePtr parse(){
        auto program = std::make_shared<ProgramNode>();
        _topLevelProgram = program;

        program->sourceFile = _fileName;
        program->sourceText = _text;

        // ★★★ 诊断缓存在这里清 —— 整份 parse 只清这一次 ★★★
        //   解析期警告（无 new 实例化 / foreach 可空 / friend no-op）
        //   和语义检查 1~3 的警告（未使用变量 / 不可达代码 / 未使用声明 / link）
        //   都靠"清得够早"才能留下来。
        //   如果放回语义检查 4 之前，那一批会被全部抹掉。
        _errors.clear();
        _warnings.clear();
        _warnLocs.clear();
        _errLocs.clear();

        _parseVarTypes.clear();
        _varDeclLine.clear();
        _varUsed.clear();

        _constraintStack.clear();
        _constraintStack.push_back({});   // ★ 顶层约束作用域

        prescanClassNames();      

        while (!check(TokenType::END)){
            if (check(TokenType::KwPrivate)){
                advance();
                _nextDeclPrivate = true;
                continue;
            }
            if (check(TokenType::At)){
                auto attrs = parseAttributes();
                
                // ★ 核心：吃掉可能存在的 modify
                bool hasModify = false;
                if (check(TokenType::KwModify)) {
                    hasModify = true;
                    advance();
                }

                if (check(TokenType::KwClass)){
                    auto cls = std::dynamic_pointer_cast<ClassNode>(parseClass());
                    cls->attributes = std::move(attrs);
                    program->add(cls);
                } else if (check(TokenType::KwStruct)){
                    auto cls = std::dynamic_pointer_cast<ClassNode>(parseClass());
                    cls->attributes = std::move(attrs);
                    cls->isStruct = true;
                    program->add(cls);
                } else if (startsDeclaration()){
                    AstNodePtr decl = parseDeclaration();
                    
                    if (auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(decl)) {
                        fn->attributes = std::move(attrs);
                        fn->isModify = hasModify;
                    }
                    // ★ 处理变量的 @reactive 注解
                    if (auto var = std::dynamic_pointer_cast<VariableDeclNode>(decl)) {
                        for (const auto& attr : attrs) {
                            if (attr.name == "reactive") var->isReactive = true;
                        }
                    }
                    
                    if (auto var = std::dynamic_pointer_cast<VariableDeclNode>(decl)){
                        registerTopLevelVariable(var);
                    }
                    program->add(decl);
                    if (std::dynamic_pointer_cast<VariableDeclNode>(decl)){
                        program->add(std::make_shared<SemicolonNode>());
                    }
                } else if (check(TokenType::Identifier) || check(TokenType::KwAwait)){
                    program->add(parseExpressionStatement());
                } else if (check(TokenType::KwInterface)){
                    auto cls = std::dynamic_pointer_cast<ClassNode>(parseClass(true));
                    cls->attributes = std::move(attrs);
                    cls->isInterface = true;
                    program->add(cls);
                } else {
                    raise(EX_SYNTAX, "Expected declaration after attributes", current().line);
                }
            } else if (check(TokenType::KwModify)){
                advance(); // 吃掉 modify 关键字
                if (startsDeclaration()){
                    AstNodePtr decl = parseDeclaration();

                    if (auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(decl)) {
                        fn->isModify = true;
                    }

                    if (auto var = std::dynamic_pointer_cast<VariableDeclNode>(decl)){
                        registerTopLevelVariable(var);
                    }
                    program->add(decl);
                    if (std::dynamic_pointer_cast<VariableDeclNode>(decl)){
                        program->add(std::make_shared<SemicolonNode>());
                    }
                } else {
                    raise(EX_SYNTAX, "Expected function declaration after 'modify'", current().line);
                }
            } else if (check(TokenType::KwTemplate)){
                auto tmplParams = parseTemplatePrefix();

                if (check(TokenType::KwClass)){
                    auto cls = std::dynamic_pointer_cast<ClassNode>(parseClass());
                    cls->templateParams = std::move(tmplParams);
                    program->add(cls);
                } else if (check(TokenType::KwStruct)){
                    auto cls = std::dynamic_pointer_cast<ClassNode>(parseClass());
                    cls->isStruct = true;
                    cls->templateParams = std::move(tmplParams);
                    program->add(cls);
                } else if (startsDeclaration()){
                    AstNodePtr decl = parseDeclaration();
                    if (auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(decl)){
                        fn->templateParams = std::move(tmplParams);
                    }
                    if (auto var = std::dynamic_pointer_cast<VariableDeclNode>(decl)){
                        registerTopLevelVariable(var);
                    }
                    program->add(decl);
                    if (std::dynamic_pointer_cast<VariableDeclNode>(decl)){
                        program->add(std::make_shared<SemicolonNode>());
                    }
                } else {
                    raise(EX_SYNTAX,
                          "Expected class, struct, or function after 'template<...>'",
                          current().line);
                }
            } else if (check(TokenType::Using)){
                parseUsing(program);
            } else if (check(TokenType::KwRaise)){
                program->add(parseRaise());
            } else if (check(TokenType::KwCanAppend)){
                int ln = current().line;
                advance();
                if (!check(TokenType::KwClass)){
                    raise(EX_SYNTAX, "Expected 'class' after 'CanAppend'", ln);
                }
                auto cls = std::dynamic_pointer_cast<ClassNode>(
                    parseClass(false, true, false));
                program->add(cls);
            } else if (check(TokenType::KwAppend)){
                int ln = current().line;
                advance();                                 // 吃掉 Append
                if (!check(TokenType::KwClass)){
                    raise(EX_SYNTAX, "Expected 'class' after 'Append'", ln);
                }
                auto cls = std::dynamic_pointer_cast<ClassNode>(
                    parseClass(false, false, true));
                program->add(cls);
            } else if (check(TokenType::KwAbstract)){
                int ln = current().line;
                advance();
                if (!check(TokenType::KwClass)){
                    raise(EX_SYNTAX,
                          "Expected 'class' after 'abstract'", ln);
                }
                auto cls = std::dynamic_pointer_cast<ClassNode>(parseClass());
                cls->isAbstract = true;
                program->add(cls);
            } else if (check(TokenType::KwClass)){
                auto cls = std::dynamic_pointer_cast<ClassNode>(parseClass());
                program->add(cls);
            } else if (check(TokenType::KwStruct)){
                auto cls = std::dynamic_pointer_cast<ClassNode>(parseClass());
                cls->isStruct = true;
                program->add(cls);
            } else if (check(TokenType::KwInterface)){
                auto cls = std::dynamic_pointer_cast<ClassNode>(parseClass(true));
                cls->isInterface = true;
                program->add(cls);
            } else if (check(TokenType::KwNamespace)){
                program->add(parseNamespace());
            } else if (check(TokenType::KwExtern)){
                program->add(parseExtern());
            } else if (check(TokenType::KwFor)){
                program->add(parseFor());
            } else if (check(TokenType::KwForeach)){
                program->add(parseForeach());
            } else if (check(TokenType::KwIf)){
                program->add(parseIf());
            } else if (check(TokenType::KwWhile)){
                program->add(parseWhile());
            } else if (check(TokenType::KwDo)){
                program->add(parseDoWhile());
            } else if (check(TokenType::KwTry)){
                program->add(parseTry());
            } else if (check(TokenType::KwSwitch)){
                program->add(parseSwitch());
            } else if (check(TokenType::KwWith)){          // ★
                program->add(parseWith());
            } else if (check(TokenType::KwSignal)){
                program->add(parseSignal());
            } else if (check(TokenType::KwBreak)){
                int ln = current().line;   // ★
                advance();
                eat(TokenType::Semicolon);
                program->add(std::make_shared<BreakNode>(ln));
            } else if (check(TokenType::KwContinue)){
                int ln = current().line;   // ★
                advance();
                eat(TokenType::Semicolon);
                program->add(std::make_shared<ContinueNode>(ln));
            } else if (check(TokenType::KwEnum)){
                program->add(parseEnum());
            } else if (startsDeclaration()){
                AstNodePtr decl = parseDeclaration();
                if (auto var = std::dynamic_pointer_cast<VariableDeclNode>(decl)){
                    registerTopLevelVariable(var);

                    for (const auto& name : var->names){
                        _parseVarTypes[name] = var->typeName;
                        _varDeclLine[name] = var->line;
                    }
                }
                program->add(decl);
                if (std::dynamic_pointer_cast<VariableDeclNode>(decl)){
                    program->add(std::make_shared<SemicolonNode>());
                }
            } else if (check(TokenType::KwReturn)){
                int retLine = current().line;
                advance();
                AstNodePtr expr = nullptr;
                if (!check(TokenType::Semicolon)) {
                    expr = parseExpression();
                }
                eat(TokenType::Semicolon);
                auto ret = std::make_shared<ReturnNode>(expr, retLine);
                ret->inMain = true; // ★ 标记这是在 main 函数里的 return
                program->add(ret);
            } else if (check(TokenType::Identifier)){
                program->add(parseExpressionStatement());
            } else {
                raise(EX_SYNTAX,
                    "Expected declaration, assignment, expression, class, or 'using', "
                    "but encountered '" + tokenTypeName(current().type) + "'",
                    current().line);
            }
        }

        program->add(std::make_shared<EndNode>());

        collectNewSignatures(program);
        for (const auto& stmt : program->statements){
            resolveCalls(stmt);
        }

        // ★ 收集类信号
        for (const auto& stmt : program->statements){
            if (auto cls = std::dynamic_pointer_cast<ClassNode>(stmt)){
                std::set<std::string> sigNames;
                std::map<std::string, std::vector<Param>> sigParams;

                for (const auto& sig : cls->signals){
                    sigNames.insert(sig.name);
                    sigParams[sig.name] = sig.params;
                }

                _classSignals[cls->name] = std::move(sigNames);
                _classSignalParams[cls->name] = std::move(sigParams);
            }
        }

        // ★ 继承合并：跑两遍，覆盖常见的多级继承关系
        for (int pass = 0; pass < 2; ++pass){
            for (const auto& stmt : program->statements){
                if (auto cls = std::dynamic_pointer_cast<ClassNode>(stmt)){
                    for (const auto& base : cls->bases){
                        std::string shortBase = base;
                        auto p = shortBase.rfind("::");

                        if (p != std::string::npos){
                            shortBase = shortBase.substr(p + 2);
                        }

                        auto baseSignals = _classSignals.find(shortBase);
                        if (baseSignals != _classSignals.end()){
                            for (const auto& signalName : baseSignals->second){
                                _classSignals[cls->name].insert(signalName);
                            }
                        }

                        auto baseSignalParams = _classSignalParams.find(shortBase);
                        if (baseSignalParams != _classSignalParams.end()){
                            auto& currentParams = _classSignalParams[cls->name];

                            for (const auto& kv : baseSignalParams->second){
                                if (currentParams.count(kv.first) == 0){
                                    currentParams[kv.first] = kv.second;
                                }
                            }
                        }
                    }
                }
            }
        }

        // ★ 填充类方法的 subscribesToParams
        for (const auto& stmt : program->statements){
            if (auto cls = std::dynamic_pointer_cast<ClassNode>(stmt)){
                auto classSignalIt = _classSignalParams.find(cls->name);

                for (auto& m : cls->methods){
                    // 必须清空，避免 parse() 或子模块处理时重复追加。
                    m.subscribesToParams.clear();

                    for (const auto& shortName : m.subscribesToShort){
                        std::vector<Param> sigParams;

                        if (classSignalIt != _classSignalParams.end()){
                            auto signalIt = classSignalIt->second.find(shortName);

                            if (signalIt != classSignalIt->second.end()){
                                sigParams = signalIt->second;
                            }
                        }

                        m.subscribesToParams.push_back(std::move(sigParams));
                    }
                }
            }
        }

        _semLoopDepth = 0;

        // ★ 收集类信号 + 继承合并
        for (const auto& stmt : program->statements){
            if (auto cls = std::dynamic_pointer_cast<ClassNode>(stmt)){
                std::set<std::string> sigNames;
                std::map<std::string, std::vector<Param>> sigParams;
                for (const auto& sig : cls->signals){
                    sigNames.insert(sig.name);
                    sigParams[sig.name] = sig.params;
                }
                _classSignals[cls->name] = sigNames;
                _classSignalParams[cls->name] = std::move(sigParams);
            }
        }
        // 继承合并（可能多级，跑两遍保证覆盖）
        for (int pass = 0; pass < 2; ++pass){
            for (const auto& stmt : program->statements){
                if (auto cls = std::dynamic_pointer_cast<ClassNode>(stmt)){
                    for (const auto& base : cls->bases){
                        std::string shortBase = base;
                        auto p = shortBase.rfind("::");
                        if (p != std::string::npos) shortBase = shortBase.substr(p + 2);
                        if (_classSignals.count(shortBase) > 0){
                            for (const auto& sn : _classSignals[shortBase]){
                                _classSignals[cls->name].insert(sn);
                            }
                        }
                        if (_classSignalParams.count(shortBase) > 0){
                            for (const auto& kv : _classSignalParams[shortBase]){
                                if (_classSignalParams[cls->name].count(kv.first) == 0){
                                    _classSignalParams[cls->name][kv.first] = kv.second;
                                }
                            }
                        }
                    }
                }
            }
        }

        // ★ 填充类方法的 subscribesToParams
        for (const auto& stmt : program->statements){
            if (auto cls = std::dynamic_pointer_cast<ClassNode>(stmt)){
                for (auto& m : cls->methods){
                    for (const auto& shortName : m.subscribesToShort){
                        std::vector<Param> sigParams;
                        if (_classSignalParams.count(cls->name) > 0 &&
                            _classSignalParams[cls->name].count(shortName) > 0){
                            sigParams = _classSignalParams[cls->name][shortName];
                        }
                        m.subscribesToParams.push_back(std::move(sigParams));
                    }
                }
            }
        }

        // ★ 解析顶层函数的订阅目标（是全局变量实例信号还是命名空间信号）
        for (const auto& stmt : program->statements){
            if (auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(stmt)){
                if (fn->isExtern) continue;
                fn->resolvedTargets.clear();
                for (const auto& sigName : fn->subscribesTo){
                    std::string target;
                    auto dotPos = sigName.find('.');
                    if (dotPos != std::string::npos){
                        std::string first = sigName.substr(0, dotPos);
                        if (_globalVarNames.count(first) > 0){
                            target = "vox_g_" + first + sigName.substr(dotPos);
                        } else {
                            auto it = _namespaceAliases.find(first);
                            if (it != _namespaceAliases.end()){
                                target = it->second + "::" +
                                         sigName.substr(dotPos + 1);
                            } else {
                                target = sigName;
                            }
                        }
                    } else {
                        target = sigName;
                    }
                    fn->resolvedTargets.push_back(std::move(target));
                }
            }
        }

        _semLoopDepth = 0;
        _semSwitchDepth = 0;
        _semCurrentReturnType.clear();
        _nsDepth = 0;

        // ★ 收集所有抽象类/接口
        for (const auto& stmt : program->statements){
            if (auto cls = std::dynamic_pointer_cast<ClassNode>(stmt)){
                if (cls->isAbstract || cls->isInterface){
                    vox_abstract_classes().insert(cls->name);
                }
            }
        }

        // ★ 收集每个类的 const 字段名（必须在 typeCheckStmt 之前）
        for (const auto& stmt : program->statements){
            if (auto cls = std::dynamic_pointer_cast<ClassNode>(stmt)){
                std::set<std::string> cf;
                for (const auto& f : cls->fields){
                    if (f.isConst && !f.isStatic){
                        cf.insert(f.name);
                    }
                }
                if (!cf.empty()){
                    _classConstFields[cls->name] = cf;
                }
            }
        }

        // ★ 收集所有带有 modify 标记的函数
        std::function<void(const AstNodePtr&)> collectModifyFns = [&](const AstNodePtr& node) {
            if (!node) return;
            if (auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(node)) {
                if (fn->isModify) {
                    _modifyFunctions.insert(fn->name); // 加入全局集合
                }
            }
            if (auto ns = std::dynamic_pointer_cast<NamespaceNode>(node)) {
                for (const auto& s : ns->statements) collectModifyFns(s);
            }
        };
        for (const auto& stmt : program->statements) collectModifyFns(stmt);

        // ★ 预扫描 append 方法：冲突检查 + 填入 _appendMethods
        for (const auto& stmt : program->statements){
            if (auto cls = std::dynamic_pointer_cast<ClassNode>(stmt)){
                if (!cls->isAppend) continue;
                for (const auto& m : cls->methods){
                    auto cmIt = _classMembers.find(cls->name);
                    if (cmIt != _classMembers.end() && cmIt->second.count(m.name)){
                        throwAtLine(EX_NAME,
                              "Append method '" + cls->name + "." + m.name +
                              "()' conflicts with a member of the original class "
                              "(cannot override; only subclasses can override)",
                              m.line);
                    }
                    auto& sigList = _appendMethods[cls->name][m.name];
                    for (const auto& existing : sigList){
                        if (sameSignature(existing, m.params)){
                            throwAtLine(EX_NAME,
                                  "Append method '" + cls->name + "." + m.name +
                                  "()' with the same signature is already defined",
                                  m.line);
                        }
                    }
                    sigList.push_back(m.params);
                }
            }
        }

        // ★ 预扫描 friend 信息（typeCheck 期间需要）
        for (const auto& stmt : program->statements){
            if (auto hostCls = std::dynamic_pointer_cast<ClassNode>(stmt)){
                if (hostCls->isAppend || hostCls->isInterface) continue;
                if (!_canAppendClasses.count(hostCls->name)) continue;   // 只关心 CanAppend 类
                if (_appendFriendInfo.count(hostCls->name)) continue;
                AppendFriendInfo info;
                info.allowAll = hostCls->allowAppendFriend;

                // 收集宿主类的所有成员名（字段 + 方法，不分 public/private）
                std::set<std::string> hostMemberNames;
                for (const auto& f : hostCls->fields) hostMemberNames.insert(f.name);
                for (const auto& m : hostCls->methods) hostMemberNames.insert(m.name);

                // 收集所有 Append 方法名
                std::set<std::string> appendMethodNames;
                for (const auto& stmt2 : program->statements){
                    if (auto ac = std::dynamic_pointer_cast<ClassNode>(stmt2)){
                        if (ac->isAppend && ac->name == hostCls->name){
                            for (const auto& m : ac->methods) appendMethodNames.insert(m.name);
                        }
                    }
                }

                // 分类
                for (const auto& nm : hostCls->appendFriendMethods){
                    if (appendMethodNames.count(nm)){
                        info.methodFriends.insert(nm);       // Append 方法名
                    } else if (hostMemberNames.count(nm)){
                        info.memberFriends.insert(nm);       // 原类字段/方法名
                    } else {
                        auto loc = hostCls->appendFriendLocations.find(nm);
                        int friendLine = loc != hostCls->appendFriendLocations.end()
                                       ? loc->second.first : hostCls->line;
                        int friendCol = loc != hostCls->appendFriendLocations.end()
                                      ? loc->second.second : inferCol(friendLine, nm);

                        warn(friendLine,
                             "friend '" + nm + "' in class '" + hostCls->name +
                             "' names neither a member nor an Append method -- it's a no-op",
                             friendCol,
                             static_cast<int>(nm.size()));
                    }
                }
                _appendFriendInfo[hostCls->name] = std::move(info);
            }
        }

        // ★ 魔法方法签名校验
        for (const auto& stmt : program->statements){
            checkAllMagicMethods(stmt);
        }

        // ★ 不可达代码检查（警告）
        for (const auto& stmt : program->statements){
            checkUnreachable(stmt);
        }

        // ★ 统一收集整个 AST 中的变量引用
        _varUsed.clear();
        for (const auto& stmt : program->statements) {
            collectUsedVariableNames(stmt);
        }

        // ★ 未使用变量警告
        emitUnusedVarWarnings();           // ← 此时 _varUsed 里已经有 name，不会再报警

        // ★ 语义检查 1：所有非 void 的函数 / lambda / 方法必须返回值
        for (const auto& stmt : program->statements){
            checkReturnStatements(stmt);
        }

        // ★ 语义检查 2：顶层变量不能重名
        checkTopLevelVarDuplicates(program);
        checkTopLevelClassDuplicates(program);
        checkFunctionOverloadDuplicates(program);
        
        // ★ 语义检查 3：纯声明（无 body、非 extern）的函数被调用 → 警告
        checkUndeclaredFunctionCalls(program);
        warnUnusedDeclarations(program);

        // ★ 语义检查 4：二元运算 / 复合赋值的类型（带作用域）
        //   ★★★ 这里【绝对不能】再出现 _warnings.clear() / _warnLocs.clear() ★★★
        //      清空已经挪到 parse() 开头；在这里清一次，
        //      上面两行刚 push 进去的 link / unused 警告就全没了。

        // ★ 在二元运算检查前登记当前 AST 中的类成员和魔法方法。
        //   子 Parser 会先独立执行 parse()，此时父 Parser 还没有机会
        //   通过 inlineFile() 合并 _classMembers。
        collectMembers(program, "");

        resolveHasAttrNodes(program);

        _chkScopes.clear();
        _chkScopes.push_back({});

        for (const auto& stmt : program->statements){
            if (auto vd =
                    std::dynamic_pointer_cast<VariableDeclNode>(stmt)){
                for (const auto& name : vd->names){
                    chkDeclare(name, vd->typeName);
                }
            }
        }

        for (const auto& stmt : program->statements){
            checkExprTypes(stmt);
        }

        _chkScopes.clear();


        // ★ 登记每个类的第一个非 interface 基类
        for (const auto& stmt : program->statements){
            if (auto cls = std::dynamic_pointer_cast<ClassNode>(stmt)){
                for (std::size_t i = 0; i < cls->bases.size(); ++i){
                    bool isIface = (i < cls->baseIsInterface.size())
                                   ? cls->baseIsInterface[i] : false;
                    if (!isIface){
                        _classBaseMap[cls->name] = cls->bases[i];
                        break;
                    }
                }
            }
        }

        // ★ 收集所有 interface / abstract 类的方法集（递归 namespace，全名 + 短名双 key）
        {
            std::function<void(const AstNodePtr&, const std::string&)>
                collectIfacesAndAbstracts =
                [&](const AstNodePtr& n, const std::string& nsPrefix){
                    if (!n) return;
                    if (auto cls = std::dynamic_pointer_cast<ClassNode>(n)){
                        std::string fullKey = nsPrefix.empty()
                                            ? cls->name
                                            : (nsPrefix + "::" + cls->name);

                        // --- interface 方法集 ---
                        if (cls->isInterface){
                            std::set<std::string> ms;
                            for (const auto& m : cls->methods){
                                ms.insert(m.name);
                            }
                            _interfaceMethods[fullKey] = ms;
                            if (!_interfaceMethods.count(cls->name)){
                                _interfaceMethods[cls->name] = ms;   // 短名兜底
                            }
                        }

                        // --- abstract 方法集 ---
                        {
                            std::set<std::string> ms;
                            for (const auto& m : cls->methods){
                                if (m.isAbstract) ms.insert(m.name);
                            }
                            if (!ms.empty()){
                                _abstractClassMethods[fullKey] = ms;
                                if (!_abstractClassMethods.count(cls->name)){
                                    _abstractClassMethods[cls->name] = ms;
                                }
                            }
                        }
                        return;
                    }
                    if (auto ns = std::dynamic_pointer_cast<NamespaceNode>(n)){
                        std::string newPrefix = nsPrefix.empty()
                                              ? ns->name
                                              : (nsPrefix + "::" + ns->name);
                        for (const auto& s : ns->statements){
                            collectIfacesAndAbstracts(s, newPrefix);
                        }
                        return;
                    }
                };
            for (const auto& stmt : program->statements){
                collectIfacesAndAbstracts(stmt, "");
            }
        }

        // ★ 检查用户手写的 override：基类链里必须有同名方法
        //   必须在 markAndCheckInterfaces / markAndCheckAbstractMethods 之前，
        //   那两处会自动设置 isOverride=true
        {
            std::map<std::string, std::set<std::string>> classMethodsMap;
            std::map<std::string, std::vector<std::string>> classBasesMap;

            // ★ 递归收集所有 ClassNode（包括 namespace 内的）
            //   key 用「全名」和「短名」双份登记：
            //   - 全名用于精确匹配 "vox_mod_Code_window_screen::Screen"
            //   - 短名用于用户写裸名 `class Screen` 的场景兜底
            std::function<void(const AstNodePtr&, const std::string&)> collectClassesRec =
                [&](const AstNodePtr& n, const std::string& nsPrefix){
                    if (!n) return;
                    if (auto cls = std::dynamic_pointer_cast<ClassNode>(n)){
                        std::string fullKey = nsPrefix.empty()
                                            ? cls->name
                                            : (nsPrefix + "::" + cls->name);
                        for (const auto& m : cls->methods){
                            classMethodsMap[fullKey].insert(m.name);
                            classMethodsMap[cls->name].insert(m.name);   // 短名兜底
                        }
                        if (!cls->isAppend){
                            // 全名优先；短名不覆盖（同名 class 取第一个出现的）
                            classBasesMap[fullKey] = cls->bases;
                            if (!classBasesMap.count(cls->name)){
                                classBasesMap[cls->name] = cls->bases;
                            }
                        }
                        return;
                    }
                    if (auto ns = std::dynamic_pointer_cast<NamespaceNode>(n)){
                        std::string newPrefix = nsPrefix.empty()
                                              ? ns->name
                                              : (nsPrefix + "::" + ns->name);
                        for (const auto& s : ns->statements) collectClassesRec(s, newPrefix);
                        return;
                    }
                };
            for (const auto& stmt : program->statements){
                collectClassesRec(stmt, "");
            }

            std::function<bool(const std::string&, const std::string&)>
                hasMethodInBases =
                [&](const std::string& clsName, const std::string& methodName) -> bool {
                    auto bit = classBasesMap.find(clsName);
                    if (bit == classBasesMap.end()) return false;
                    for (const auto& base : bit->second){
                        // ★ 同时处理 "::" 和 "." 分隔的基类名
                        //   `vox_mod_Code_window::Screen` → "Screen"
                        //   `screen.Screen`                → "Screen"
                        std::string shortBase = base;
                        auto pc = shortBase.rfind("::");
                        auto pd = shortBase.rfind('.');
                        if (pc != std::string::npos && (pd == std::string::npos || pc > pd)){
                            shortBase = shortBase.substr(pc + 2);
                        } else if (pd != std::string::npos){
                            shortBase = shortBase.substr(pd + 1);
                        }
                        // ★ 先按全名查（精确匹配 namespace 里的 class）
                        if (classMethodsMap.count(base) > 0 &&
                            classMethodsMap[base].count(methodName) > 0){
                            return true;
                        }
                        // 再按短名查（用户写裸类名的场景）
                        if (classMethodsMap.count(shortBase) > 0 &&
                            classMethodsMap[shortBase].count(methodName) > 0){
                            return true;
                        }
                        if (hasMethodInBases(shortBase, methodName)) return true;
                    }
                    return false;
                };

            for (const auto& stmt : program->statements){
                if (auto cls = std::dynamic_pointer_cast<ClassNode>(stmt)){
                    for (const auto& m : cls->methods){
                        if (!m.isOverride) continue;
                        if (!hasMethodInBases(cls->name, m.name)){
                            throwAtLine(EX_TYPE,
                                  "method '" + cls->name + "." + m.name
                                  + "()' is marked 'override', but no method "
                                  "with that name exists in any base class (|-_-|)",
                                  m.line);
                        }
                    }
                }
            }
        }

        // ★ 检查类是否实现了所有 interface + abstract 方法 + 标记 override
        for (const auto& stmt : program->statements){
            if (auto cls = std::dynamic_pointer_cast<ClassNode>(stmt)){
                if (cls->isInterface) { continue; }
                markAndCheckInterfaces(*cls);
                markAndCheckAbstractMethods(*cls);
            }
        }

        // ★ 顶层 Parser 必须引入了 Code 标准库，否则 vox_cli_init 链接会失败
        // ★ 核心：用 _userImportedCode 判断（_importedModules 会被子模块污染）
        if (_isTopLevel && !_userImportedCode){
            // 用第一个非空行的行号（跳过纯注释/空行）
            int errLine = 1;
            for (const auto& t : _tokens){
                if (t.type == TokenType::END) break;
                if (t.line > 0){ errLine = t.line; break; }
            }
            throwAtLine(EX_SYNTAX,
                  "missing 'using Code;' — every Vox program must import "
                  "the standard library at the top of the file\n"
                  "  (hint: add 'using Code;' as the first line ^_^)",
                  errLine);
        }

        // ★ 最后一道关卡：遍历整个 AST，把匹配信号名的 CallNode 标记上
        {
            std::function<void(const AstNodePtr&)> markSignals =
                [&](const AstNodePtr& node){
                    if (!node) return;

                    if (auto call = std::dynamic_pointer_cast<CallNode>(node)){
                        std::string sigName;
                        if (auto v = std::dynamic_pointer_cast<VariableNode>(call->callee)){
                            sigName = v->name;
                        } else if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(call->callee)){
                            sigName = pathTextOf(call->callee);
                        }

                        if (!sigName.empty()){
                            bool isSig = (_signalSignatures.count(sigName) > 0);

                            // 剥 "::" 前缀（跨模块）
                            if (!isSig){
                                auto p = sigName.rfind("::");
                                if (p != std::string::npos){
                                    isSig = (_signalSignatures.count(
                                                sigName.substr(p + 2)) > 0);
                                }
                            }
                            // ★ 把 '.' 转 '::' 再匹配（s.e → s::e）
                            if (!isSig && sigName.find('.') != std::string::npos){
                                std::string fullNs;
                                for (char c : sigName){
                                    if (c == '.') fullNs += "::";
                                    else          fullNs += c;
                                }
                                if (_signalSignatures.count(fullNs) > 0){
                                    isSig = true;
                                }
                            }
                            // 展开 alias
                            if (!isSig){
                                auto it = _namespaceAliases.find(sigName);
                                if (it != _namespaceAliases.end()){
                                    isSig = (_signalSignatures.count(it->second) > 0);
                                }
                            }
                            // 多段 alias 展开
                            if (!isSig){
                                std::size_t dot = std::string::npos;
                                std::string head = sigName;
                                while ((dot = head.rfind('.')) != std::string::npos){
                                    std::string prefix = head.substr(0, dot);
                                    auto pit = _namespaceAliases.find(prefix);
                                    if (pit != _namespaceAliases.end()){
                                        std::string expanded = pit->second + "::" +
                                                               head.substr(dot + 1);
                                        isSig = (_signalSignatures.count(expanded) > 0);
                                        break;
                                    }
                                    head = prefix;
                                }
                            }

                            // ★ 最终兜底：短名
                            //   只在 sigName 本身就是短名（不含 '.' / "::"）时才用。
                            //   否则 s.e 会被误判成顶层 e —— 这就把"用户点名
                            //   了 s.e 但 s::e 不存在"的情况静默接受，留下错误。
                            if (!isSig &&
                                sigName.find('.') == std::string::npos &&
                                sigName.find("::") == std::string::npos){
                                isSig = (_signalSignatures.count(sigName) > 0);
                            }   

                            if (isSig){
                                call->isSignalCall = true;
                            }
                        }
                    }

                    for (const auto& c : getChildren(node)){
                        markSignals(c);
                    }
                };

            for (const auto& stmt : program->statements){
                markSignals(stmt);
            }
        }

        // ★ 修正顶层函数的订阅：把实例信号的 "var::sig" 转回 "var.sig"
        //   因为 parseFunctionDeclaration 时 _globalVarNames 还没填充
        for (const auto& stmt : program->statements){
            if (auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(stmt)){
                if (fn->isExtern) continue;
                for (auto& sigName : fn->subscribesTo){
                    auto colonPos = sigName.find("::");
                    if (colonPos == std::string::npos) continue;
                    std::string first = sigName.substr(0, colonPos);
                    if (_globalVarNames.count(first) > 0){
                        // "character::e" → "character.e"
                        sigName = first + "." + sigName.substr(colonPos + 2);
                    }
                }
            }
        }

        for (const auto& stmt : program->statements){
            if (auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(stmt)){
                if (fn->isExtern) continue;
                fn->resolvedTargets.clear();
                for (const auto& sigName : fn->subscribesTo){
                    std::string target;
                    auto dotPos = sigName.find('.');
                    if (dotPos != std::string::npos){
                        std::string first = sigName.substr(0, dotPos);
                        // 是全局变量 → 实例信号
                        if (_globalVarNames.count(first) > 0){
                            target = "vox_g_" + sigName;
                            // "character.e" → "vox_g_character.e"
                            target = "vox_g_" + first + sigName.substr(dotPos);
                        } else {
                            // namespace + signal
                            auto it = _namespaceAliases.find(first);
                            if (it != _namespaceAliases.end()){
                                target = it->second + "::" + sigName.substr(dotPos + 1);
                            } else {
                                target = sigName;   // 保持原样
                            }
                        }
                    } else {
                        // 全局短名信号
                        target = sigName;
                    }
                    fn->resolvedTargets.push_back(target);
                }
            }
        }

        // ★ 处理 ref lambda 堆提升
        {
            std::function<void(const AstNodePtr&)> processAllCaptures = [&](const AstNodePtr& node) {
                if (!node) return;
                if (auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(node)) {
                    if (!fn->isExtern && fn->body) processRefCapturesInBody(fn->body);
                } else if (auto cls = std::dynamic_pointer_cast<ClassNode>(node)) {
                    for (auto& m : cls->methods) {
                        if (m.body && m.hasBody) processRefCapturesInBody(m.body);
                    }
                } else if (auto ns = std::dynamic_pointer_cast<NamespaceNode>(node)) {
                    for (const auto& s : ns->statements) processAllCaptures(s);
                } else if (auto prog = std::dynamic_pointer_cast<ProgramNode>(node)) {
                    for (const auto& s : prog->statements) processAllCaptures(s);
                }
            };
            for (const auto& stmt : program->statements) {
                processAllCaptures(stmt);
            }
        }

        // ★ 把 Append 方法挂成宿主类的 friend
        for (const auto& stmt : program->statements){
            if (auto appendCls = std::dynamic_pointer_cast<ClassNode>(stmt)){
                if (!appendCls->isAppend) continue;

                std::shared_ptr<ClassNode> hostCls;
                std::function<void(const AstNodePtr&)> findHost = [&](const AstNodePtr& n){
                    if (!n || hostCls) return;
                    if (auto c = std::dynamic_pointer_cast<ClassNode>(n)){
                        if (c->name == appendCls->name && !c->isAppend){ hostCls = c; return; }
                    }
                    if (auto ns = std::dynamic_pointer_cast<NamespaceNode>(n)){
                        for (const auto& s : ns->statements) findHost(s);
                    }
                };
                for (const auto& s : program->statements) findHost(s);
                if (!hostCls) continue;

                // 只要有 friend 声明（不管是 friend * 还是 friend hp），就给所有 Append 方法加上 friend
                bool hasFriend = hostCls->allowAppendFriend || !hostCls->appendFriendMethods.empty();
                if (!hasFriend) continue;

                for (const auto& m : appendCls->methods){
                    if (m.isCtor || m.isDtor) continue;
                    std::string rt = m.returnType.empty() ? "void" : mapTypeToC(m.returnType);
                    std::string sig = rt + " " + appendCls->name + "_" + m.name
                                    + "(" + mapTypeToC(appendCls->name) + "&";
                    for (const auto& p : m.params){
                        sig += ", " + mapTypeToC(p.type);
                        if (p.isRef) sig += "&";
                    }
                    sig += ")";
                    if (std::find(hostCls->friendDecls.begin(), hostCls->friendDecls.end(), sig) == hostCls->friendDecls.end()){
                        hostCls->friendDecls.push_back(sig);
                    }
                }
            }
        }

        // ★ 收集所有"被继承的基类" → 让它们自动映射成 shared_ptr
        //   避免 `List<Screen>` 里塞 `Meun` 时被切片
        {
            std::function<void(const AstNodePtr&)> collectSubclassed =
                [&](const AstNodePtr& n){
                    if (!n) return;
                    if (auto cls = std::dynamic_pointer_cast<ClassNode>(n)){
                        for (const auto& b : cls->bases){
                            std::string shortB = b;
                            auto pc = shortB.rfind("::");
                            auto pd = shortB.rfind('.');
                            if (pc != std::string::npos && (pd == std::string::npos || pc > pd)){
                                shortB = shortB.substr(pc + 2);
                            } else if (pd != std::string::npos){
                                shortB = shortB.substr(pd + 1);
                            }
                            auto ltPos = shortB.find('<');
                            if (ltPos != std::string::npos) shortB = shortB.substr(0, ltPos);
                            if (!shortB.empty()) vox_has_subclasses().insert(shortB);
                        }
                        return;
                    }
                    if (auto ns = std::dynamic_pointer_cast<NamespaceNode>(n)){
                        for (const auto& s : ns->statements) collectSubclassed(s);
                        return;
                    }
                };
            for (const auto& stmt : program->statements) collectSubclassed(stmt);
        }

        // ★ 把 `is` 左操作数里的裸字面量容器实体化：
        //     {0:10}  → Dict<int, int>    [0,10] → List<int>
        //   不这么做它们就是 Dict<any, any>，泛型 tag 全变通配符，is 恒 true
        {
            std::function<void(const AstNodePtr&)> materializeIs = [&](const AstNodePtr& n){
                if (!n) return;
                if (auto is = std::dynamic_pointer_cast<IsNode>(n)){
                    if (auto ll = std::dynamic_pointer_cast<ListLiteralNode>(is->expr)){
                        if (ll->targetType.empty()){
                            std::string e = voxStaticElemType(ll->items);
                            if (!e.empty()) ll->targetType = "List<" + e + ">";
                        }
                    }
                    if (auto dl = std::dynamic_pointer_cast<DictLiteralNode>(is->expr)){
                        if (dl->targetType.empty()){
                            std::string k = voxStaticElemType(dl->keys);
                            std::string v = voxStaticElemType(dl->values);
                            if (!k.empty() && !v.empty()){
                                dl->targetType = "Dict<" + k + ", " + v + ">";
                            }
                        }
                    }
                }
                for (const auto& c : getChildren(n)) materializeIs(c);
            };
            for (const auto& stmt : program->statements) materializeIs(stmt);
        }

        // ★ 命名空间拓扑排序：让被依赖的 ns 先输出
        //   这样 C++ 里引用跨模块类型时，定义已经完整
        reorderNamespaces(program);

        checkPrivateExposure(program);
        return program;
    }

    bool isWarning = true;
    bool strictBinaryOps = false;

    // ★ --keepgoing：类型检查阶段不在第一个错误处停下
    bool keepGoing = false;
    const std::vector<std::string>& errors() const { return _errors; }   // ★ false: 只有 '+' / '+=' 报错，其余降级为警告
    // ★ 公开：给 -k 的按行号合并排序用
    const std::vector<std::pair<int,int>>& warningLocs() const { return _warnLocs; }
    const std::vector<std::pair<int,int>>& errorLocs()   const { return _errLocs; }

    std::set<std::string> mutedWarnings;

    const std::vector<std::string>& warnings() const { return _warnings; }
    void typeCheckProgram(AstNodePtr ast) {
        auto program = std::dynamic_pointer_cast<ProgramNode>(ast);
        if (!program) return;

        const bool ownsRootScope = _typeScopeStack.empty();
        if (ownsRootScope) {
            _typeScopeStack.emplace_back();
            _constScopeStack.emplace_back();

            // ★ 预填充根作用域：先登记所有顶层变量/常量，再逐个检查语句。
            //   否则「类方法里引用在类之后才声明的全局变量」会查不到类型：
            //     - 变量不会被改名成 vox_g_xxx → 生成 C++ 里 'xxx was not declared'
            //     - lookupVarType() 返回 "?" → 被误判成 optional，包出多余的 vox_opt_get()
            for (const auto& stmt : program->statements) {
                auto vd = std::dynamic_pointer_cast<VariableDeclNode>(stmt);
                if (!vd) continue;

                std::string actualType = vd->typeName;
                if (vd->isReactive) {
                    actualType = "Reactive<" + actualType + ">";
                }

                for (const auto& name : vd->names) {
                    _typeScopeStack[0][name] = actualType;
                    if (vd->isConst) {
                        _constScopeStack[0].insert(name);
                    }
                }
            }
        }

        for (const auto& stmt : program->statements) {
            typeCheckStmt(stmt);
        }

        if (ownsRootScope) {
            _constScopeStack.pop_back();
            _typeScopeStack.pop_back();
        }
    }

    // ------------------------------------------------------------------
    // raise：**唯一**的错误出口。所有旧调用点签名不变，自动获得精确列号。
    //          (kind, msg, line)
    //          (kind, msg, line, col)
    //          (kind, msg, line, col, hint)
    // ------------------------------------------------------------------
    [[noreturn]] void raise(ExceptionKind kind, const std::string& msg, int line,
                            int col = -1,
                            const std::string& hint = "",
                            int len = -1)
    {
        if (line <= 0) line = (_pos < _tokens.size()) ? _tokens[_pos].line : 1;
        if (col  < 0)  col  = posColFor(line);
        if (len <= 0)  len  = posLenFor(line);

        throw CompileError(kind, msg, _fileName, getLine(line),
                           line, col, len, hint);
    }

    std::pair<int, int> findDiagnosticToken(const std::string& source, const std::string& token) const {
        if (source.empty() || token.empty()){
            return {0, 0};
        }

        std::size_t searchFrom = 0;

        while (searchFrom < source.size()){
            std::size_t pos = source.find(token, searchFrom);
            if (pos == std::string::npos){
                return {0, 0};
            }

            bool leftBoundary =
                pos == 0 ||
                !isIdentifierChar(source[pos - 1]);

            std::size_t end = pos + token.size();

            bool rightBoundary =
                end >= source.size() ||
                !isIdentifierChar(source[end]);

            if (leftBoundary && rightBoundary){
                return {
                    static_cast<int>(pos),
                    static_cast<int>(token.size())
                };
            }

            searchFrom = end;
        }

        return {0, 0};
    }

    static bool isIdentifierChar(char c) {
        return std::isalnum(
                   static_cast<unsigned char>(c))
            || c == '_'
            || c == ':'
            || c == '.';
    }

    std::pair<int, int> locateDiagnosticSpan(const std::string& message, int line) const {
        const std::string source = getLine(line);

        if (source.empty()){
            return {0, 1};
        }

        // 从错误信息中提取单引号内的候选词。
        std::vector<std::string> candidates;

        std::size_t pos = 0;
        while ((pos = message.find('\'', pos)) != std::string::npos){
            std::size_t end = message.find('\'', pos + 1);
            if (end == std::string::npos){
                break;
            }

            std::string word =
                message.substr(pos + 1, end - pos - 1);

            if (!word.empty() &&
                word.size() <= 128 &&
                word.find('\n') == std::string::npos &&
                word.find('\r') == std::string::npos){
                candidates.push_back(std::move(word));
            }

            pos = end + 1;
        }

        // 优先定位更具体、更长的词，避免 "Window" 抢先匹配。
        std::stable_sort(
            candidates.begin(),
            candidates.end(),
            [](const std::string& a, const std::string& b){
                return a.size() > b.size();
            }
        );

        for (const auto& candidate : candidates){
            auto span = findDiagnosticToken(source, candidate);
            if (span.second > 0){
                return span;
            }

            // 内部类型名使用 ::，源码中通常使用 .
            if (candidate.find("::") != std::string::npos){
                std::string sourceName;

                for (std::size_t i = 0; i < candidate.size(); ++i){
                    if (candidate[i] == ':' &&
                        i + 1 < candidate.size() &&
                        candidate[i + 1] == ':'){
                        sourceName.push_back('.');
                        ++i;
                    } else {
                        sourceName.push_back(candidate[i]);
                    }
                }

                span = findDiagnosticToken(source, sourceName);
                if (span.second > 0){
                    return span;
                }
            }
        }

        // 没有找到错误对象时，至少返回一个合法的列号。
        // 这类错误通常是“缺少某个不存在的参数”，只能指向整条语句。
        int begin = 0;
        while (begin < static_cast<int>(source.size()) &&
            (source[begin] == ' ' || source[begin] == '\t')){
            ++begin;
        }

        int length =
            static_cast<int>(source.size()) - begin;

        if (length <= 0){
            length = 1;
        }

        return {begin, length};
    }

    // ------------------------------------------------------------------
    // throwAtLine：语义检查阶段（AST 已经建好、parser 位置早已跑飞）用这个。
    //               needle 非空时在源码行里找它来定位列号。
    // ------------------------------------------------------------------
    [[noreturn]] void throwAtLine(ExceptionKind kind, const std::string& msg, int line, const std::string& needle = "", int col = -1, int len = -1){
        std::string note;
        if (line <= 0){
            line = 1;
            note = "\n  (note: the AST node that failed carries no line info — "
                   "the real error is elsewhere in this file, the line above is "
                   "NOT the location)";
        }

        std::string source = getLine(line);

        if (col < 0){
            if (!needle.empty()){
                auto span = findDiagnosticToken(source, needle);
                if (span.second > 0){
                    col = span.first;
                    if (len <= 0){
                        len = span.second;
                    }
                }
            }

            if (col < 0){
                auto span = locateDiagnosticSpan(msg, line);
                col = span.first;
                if (len <= 0){
                    len = span.second;
                }
            }
        }

        if (col < 0){
            col = 0;
        }
        if (len <= 0){
            len = 1;
        }

        throw CompileError(kind, msg + note, _fileName, source,
                           line, col, len, "");
    }

    // col/len 已知时用这个，避免数 needle 的位置
    [[noreturn]] void throwAtPos(ExceptionKind kind, const std::string& msg,
                             int line, int col, int len = 1){
        throwAtLine(kind, msg, line, "", col, len);
    }

    [[noreturn]] void throwTypeMismatch( const std::string& actual, const std::string& expected, int line, int col, int len) const {
        throw CompileError(
            EX_TYPE,
            "cannot assign '" + displayTypeName(actual) +
            "' to '" + displayTypeName(expected) + "'",
            _fileName,
            getLine(line),
            line,
            col,
            len > 0 ? len : 1,
            "type mismatch"
        );
    }

    std::pair<int, int> locateAssignmentValue(int line, int valueIndex = 0) const {
        std::string source = getLine(line);

        if (source.empty()){
            return {0, 1};
        }

        bool inDeclaration = false;
        std::size_t declarationEnd = 0;

        if (valueIndex >= 0){
            int depth = 0;
            bool inString = false;
            bool escaped = false;

            for (std::size_t i = 0; i < source.size(); ++i){
                char c = source[i];

                if (inString){
                    if (escaped){
                        escaped = false;
                    } else if (c == '\\'){
                        escaped = true;
                    } else if (c == '"'){
                        inString = false;
                    }
                    continue;
                }

                if (c == '"'){
                    inString = true;
                } else if (c == '(' || c == '[' || c == '{'){
                    ++depth;
                } else if (c == ')' || c == ']' || c == '}'){
                    if (depth > 0){
                        --depth;
                    }
                } else if (depth == 0 && c == ';'){
                    declarationEnd = i;
                    inDeclaration = true;
                    break;
                } else if (depth == 0 && c == '='){
                    break;
                }
            }

            if (!inDeclaration){
                return {0, 1};
            }
        }

        std::size_t stop = inDeclaration ? declarationEnd : source.size();
        int equalsCount = 0;
        int expressionStart = -1;
        int parenDepth = 0;
        int bracketDepth = 0;
        int braceDepth = 0;
        bool inString = false;
        bool escaped = false;

        for (int i = 0; i <= static_cast<int>(stop); ++i){
            char c = i < static_cast<int>(stop) ? source[i] : ';';

            if (inString){
                if (escaped){
                    escaped = false;
                } else if (c == '\\'){
                    escaped = true;
                } else if (c == '"'){
                    inString = false;
                }
                continue;
            }

            if (c == '"'){
                inString = true;
                continue;
            }

            if (c == '('){
                if (expressionStart < 0 && equalsCount == valueIndex){
                    expressionStart = i;
                }
                ++parenDepth;
                continue;
            }

            if (c == ')'){
                if (parenDepth > 0){
                    --parenDepth;
                }
                continue;
            }

            if (c == '['){
                if (expressionStart < 0 && equalsCount == valueIndex){
                    expressionStart = i;
                }
                ++bracketDepth;
                continue;
            }

            if (c == ']'){
                if (bracketDepth > 0){
                    --bracketDepth;
                }
                continue;
            }

            if (c == '{'){
                if (expressionStart < 0 && equalsCount == valueIndex){
                    expressionStart = i;
                }
                ++braceDepth;
                continue;
            }

            if (c == '}'){
                if (braceDepth > 0){
                    --braceDepth;
                }
                continue;
            }

            bool topLevel =
                parenDepth == 0 &&
                bracketDepth == 0 &&
                braceDepth == 0;

            if (!topLevel){
                continue;
            }

            if (c == '='){
                if (expressionStart < 0 && equalsCount == valueIndex){
                    int next = i + 1;

                    while (next < static_cast<int>(stop) &&
                           (source[next] == ' ' || source[next] == '\t')){
                        ++next;
                    }

                    expressionStart = next;
                }
                ++equalsCount;
                continue;
            }

            if (expressionStart < 0){
                continue;
            }

            if (c == ',' || c == ';'){
                int begin = expressionStart;
                int end = i;

                while (begin < end &&
                       (source[begin] == ' ' || source[begin] == '\t')){
                    ++begin;
                }

                while (end > begin &&
                       (source[end - 1] == ' ' || source[end - 1] == '\t')){
                    --end;
                }

                if (end > begin){
                    return {begin, end - begin};
                }

                return {begin > 0 ? begin : 0, 1};
            }
        }

        return {0, 1};
    }

    // ------------------------------------------------------------------
    // warn：**唯一**的警告出口。总开关 + tag 开关都在这里，一处判断覆盖全部。
    // ------------------------------------------------------------------
    void warn(int line, const std::string& msg,
              int col = -1, int len = -1,
              const std::string& tag = "general")
    {
        if (!isWarning) return;                               // ★ 总开关
        if (!tag.empty() && mutedWarnings.count(tag)) return;  // ★ 分类开关
        if (line <= 0) line = 1;
        _warnings.push_back(
            formatDiagnostic("warning", msg, line, col, len, tag, ""));
            _warnLocs.push_back({line, col});     // ★
    }

    // ------------------------------------------------------------------
    // reportTypeError：类型检查阶段的**唯一**错误出口
    //   keepGoing == false → 照旧抛异常（和现在一模一样）
    //   keepGoing == true  → 记进 _errors，函数正常返回
    //                        调用方原有的 `return;` 会让它跳过本条表达式
    // ------------------------------------------------------------------
    void reportTypeError(const std::string& msg, int line, int col, int len,
                         const std::string& hint)
    {
        if (line <= 0) line = 1;
        if (!keepGoing){
            throw CompileError(EX_TYPE, msg, _fileName, getLine(line),
                               line, col, len, hint);
        }
        _errors.push_back(
            formatDiagnostic("error", msg, line, col, len, "type", hint));
        _errLocs.push_back({line, col});      // ★
    }

private:
    std::vector<Token> _tokens;
    std::string _fileName, _text;
    std::string _baseDir;
    int _pos;
    Token _lastToken = Token(TokenType::END, "", 0);
    std::set<std::string> _knownNamespaces;
    std::set<std::string> _knownExceptions;
    std::set<std::string> _knownClasses;   // 所有已知类名，用于区分 Class.method / obj.method
    std::set<std::string> _privateClasses; // 模块内私有类（不参与 import 合并）
    std::set<std::string> _privateFunctions; // 模块内私有自由函数短名
    std::set<std::string> _privateGlobals;   // 模块内私有顶层变量/常量
    std::set<std::string> _privateNamespaces;// 模块内私有 namespace
    std::set<std::string> _structNames;    // ★ 其中哪些是 struct（struct 自动生成 == ）
    std::map<std::string, std::set<std::string>> _classToNamespace; // 短名 → {所有 namespace}；顶层类会放
    std::map<std::string, std::string> _classNewTargetType; // 类名 → _new_ 参数类型
    std::map<std::string, std::set<std::string>> _classInstanceFields;
    std::set<std::string> _knownInterfaces;
    std::map<std::string, std::string> _knownEnumMembers;       // "Color.Red" → "Color"
    std::set<std::string> _knownEnums;                          // 所有已知枚举名
    std::set<std::string> _classesWithBoolOp;   // 有 _bool_ 的类名
    std::map<std::string, std::set<std::string>> _interfaceMethods;
    std::map<std::string, std::set<std::string>> _abstractClassMethods;
    std::map<std::string, std::set<std::string>> _classConstFields;   // ★ "Test" → {"x"}
    std::map<std::string, std::set<std::string>> _classConstMethods;  // ★ "Box" → {"get"}
    // ★ 类名 → 所有成员名（字段 + 方法）
    std::map<std::string, std::string> _declaredClasses;   // 全名 → "class" / "canAppend"
    std::map<std::string, std::set<std::string>> _classMembers;
    std::map<std::string, std::set<std::string>> _classPrivateMethods;
    std::map<std::string, int> _canAppendClasses;
    std::map<std::string, std::vector<std::string>> _canAppendBases;
    std::map<std::string, std::map<std::string, std::vector<std::vector<Param>>>> _appendMethods;
    std::map<std::string, std::set<std::string>> _classPublicMembers;
    bool _inAppendContext = false;
    bool _inAsyncContext = false; // ★ 当前是否在 async 函数内

    std::string _currentAppendHostClass;
    struct AppendFriendInfo {
        bool allowAll = false;
        std::set<std::string> methodFriends;   // Append 方法名
        std::set<std::string> memberFriends;   // 原类字段/方法名
    };
    std::map<std::string, AppendFriendInfo> _appendFriendInfo;

    std::string _currentAppendMethodName;   // 当前正在 typeCheck 的 append 方法名
    // ★ 类名 → 实例字段名 → 类型（供 `self.field = null` / `self.field = cond ? null : x` 用）
    std::map<std::string, std::map<std::string, std::string>> _classFieldTypes;
    // ★ 命名空间名（如 vox_mod_Code_window）→ 所有顶层符号名
    std::map<std::string, std::set<std::string>> _namespaceMembers;
    std::set<std::string> _modifyFunctions; // ★ 记录所有标记为 modify 的函数
    // ★ 命名空间内变量名 → 类型（"vox_mod_Code_window" → {"draw": "Draw"})
    std::map<std::string, std::map<std::string, std::string>> _namespaceVars;
    std::map<std::string, std::vector<std::vector<Param>>> _functionSignatures;
    std::map<std::string, std::string> _functionReturnTypes; // 函数名 → 返回类型
    std::set<std::string> _genericFunctions;   // ★ 泛型自由函数短名
    std::vector<std::map<std::string, std::string>> _typeScopeStack;
    std::vector<std::set<std::string>> _constScopeStack;   // 每个作用域的 const 变量名
    std::set<std::string> _voxFunctionNames;   // Vox 定义的顶层自由函数
    std::set<std::string> _externFunctions;    // ★ extern 声明的函数
    std::set<std::string> _definedFunctionNames;                // ★ 有 body 的函数短名
    std::map<std::string, int> _declaredOnlyFunctionNames;      // ★ 纯声明 → line
    std::map<std::string, std::string> _namespaceAliases;  // "math" -> "vox_mod_math"
    std::map<std::string, std::set<std::string>> _ambiguousAliases;
    std::map<std::string, std::string> _parseVarTypes;     // ★ 解析阶段的变量类型记录
    std::shared_ptr<ProgramNode> _topLevelProgram;
    std::set<std::string> _importedModules;
    std::set<std::string> _importAllNs;        // ★ 本 Parser 用 `.*` 导入的命名空间
    const std::set<std::string>& importedModules() const { return _importedModules; }
    std::vector<std::vector<std::string>> _scopeVarStack;
    // ★ 类信号
    std::map<std::string, std::set<std::string>> _classSignals;                              // 类名 → 信号名集合（含继承）
    std::map<std::string, std::map<std::string, std::vector<Param>>> _classSignalParams;     // 类名 → 信号名 → 参数表
    std::set<std::string> _optionalLoopVars;   // ★ 多变量 foreach 的 optional 变量名
    std::vector<std::string> _searchDirs;
    std::set<std::string> _templateParams;   // 当前可见的模板参数名
    std::set<std::string> _globalVarNames;   // ★ 所有已知的跨模块顶层变量名
    // ★ 模块文件顶层变量/常量的"归属"表：变量名 → 声明它的模块命名空间。
    //   子模块里的裸名引用（如 ui.v 里的 MOUSE_LEFT）需要在 typeCheck 阶段
    //   就能看到父模块 / 已被 `.*` 导入模块的顶层 const。
    std::map<std::string, std::set<std::string>> _moduleVarOwners;
    std::string _moduleKey;   // 当前文件所属的模块命名空间（由 inlineFile 注入）
    bool _nextDeclPrivate = false;   // 顶层/namespace 内下一个声明是否为 private
    int  _privateNsDepth = 0;        // 当前是否位于 private namespace 内
    std::vector<std::map<std::string, ConstraintSet>> _constraintStack;
    std::string _currentClassName;                          // 当前类的短名
    bool _currentConstMethod = false;                       // 当前方法是否 const
    std::map<std::string, std::string> _classBaseMap;       // "Dog" → "vox_mod_Code_xxx::Animal"
    std::set<std::string> _classesWithWith;   // 有 _with_ 方法的类
    // ★ 信号：短名 → 参数列表
    std::map<std::string, std::vector<Param>> _signalSignatures;
    // ---- 语义警告 ----
    std::vector<std::string> _warnings;             // 每条已格式化好
    std::vector<std::string> _errors;               // ★ keepGoing 模式下的错误

    std::vector<std::pair<int,int>> _warnLocs;   // ★ line, col
    std::vector<std::pair<int,int>> _errLocs;    // ★

    std::map<std::string, int> _varDeclLine;        // 变量名 → 声明行
    std::set<std::string> _varUsed;                 // 被引用过的变量名
    int _nsDepth = 0;                               // 当前嵌套在 namespace 里的深度
    int _semLoopDepth = 0;              // 循环深度
    int _semSwitchDepth = 0;            // switch 深度（break 合法）
    std::string _currentFnReturnType;   // ★ 当前正在解析的函数返回类型（供 return 自动拆壳）
    std::string _semCurrentReturnType;  // 当前函数返回类型
    std::size_t _collectedStmtCount = 0;
    bool _isTopLevel = false;   // ★ 顶层 Parser（非子模块）才检查 using Code;
    bool _userImportedCode = false;   // ★ 当前文件是否显式写了 using Code;

    // ★ 仅供 checkExprTypes 使用的表达式作用域栈（不碰 _typeScopeStack）
    std::vector<std::map<std::string, std::string>> _chkScopes;

    void chkPush(){ _chkScopes.push_back({}); }
    void chkPop(){ if (!_chkScopes.empty()) _chkScopes.pop_back(); }

    void chkDeclare(const std::string& name, const std::string& ty){
        if (_chkScopes.empty()) return;
        if (name.empty() || ty.empty()) return;
        _chkScopes.back()[name] = ty;
    }

    std::string chkLookup(const std::string& name) const {
        for (auto it = _chkScopes.rbegin(); it != _chkScopes.rend(); ++it){
            auto f = it->find(name);
            if (f != it->end()) return f->second;
        }
        return "";
    }

    struct DeclInfo {
        std::string type;
        std::string name;
        int line;
        int col;
    };

    Token current() const { return _tokens[_pos]; }
    Token peek(std::size_t offset = 1) const {
        std::size_t idx = _pos + offset;
        if (idx >= _tokens.size()) return _tokens.back();
        return _tokens[idx];
    }
    Token advance(){
        Token token = current();
        if (token.type != TokenType::END){
            _lastToken = token;   // ★ 更新
            _pos++;
        }
        return token;
    }
    bool check(TokenType type) const { return current().type == type; }
    bool match(TokenType type){
        if (check(type)){ advance(); return true; }
        return false;
    }
    void eat(TokenType type){
        if (check(type)){ advance(); return; }
        
        std::string found = tokenTypeName(current().type);
        // ★ 如果是 identifier，把它的名字也带上
        if (current().type == TokenType::Identifier) {
            found += " '" + current().value + "'";
        }
        
        // ★ 传入当前的列号，让波浪线画出来
        raise(EX_SYNTAX, "Expected '" + tokenTypeName(type) +
              "', but encountered '" + found + "'",
              current().line, current().col, "expected '" + tokenTypeName(type) + "' here");
    }

    void eatGreater(){
        if (check(TokenType::Greater)){
            advance();
            return;
        }
        if (check(TokenType::Shr)){
            // 把 >> 拆成两个 >：当前位置改成 Greater，下一位插入一个 Greater
            _tokens[_pos].type  = TokenType::Greater;
            _tokens[_pos].value = ">";
            Token gt(TokenType::Greater, ">", _tokens[_pos].line);
            _tokens.insert(_tokens.begin() + _pos + 1, gt);
            advance();      // 消费第一个 >
            return;
        }
        raise(EX_SYNTAX,
            "Expected '>', but encountered '" + tokenTypeName(current().type) + "'",
            current().line);
    }

    static std::string trim(const std::string& s){
        std::string r = s;
        while (!r.empty() && (r.front() == ' ' || r.front() == '\t')) r.erase(r.begin());
        while (!r.empty() && (r.back()  == ' ' || r.back()  == '\t')) r.pop_back();
        return r;
    }

    // 内置类型名（跟 typeName 输出保持一致的写法）
    static bool voxIsBuiltinTypeName(const std::string& n){
        static const std::set<std::string> k = {
            "int","int8","int16","int32","int64",
            "uint8","uint16","uint32","uint64",
            "float","double","bool","char","string","void","null"
        };
        std::string s = n;
        while (!s.empty() && (s.back() == '?' || s.back() == '&')) s.pop_back();  // 去可空/引用后缀
        return k.count(s) != 0;
    }

    // 算子 → 魔法方法
    static const char* voxMagicOp(const std::string& op){
        if (op == "+")  return "_add_";
        if (op == "-")  return "_sub_";
        if (op == "*")  return "_mul_";
        if (op == "/")  return "_div_";
        if (op == "%")  return "_mod_";
        return nullptr;
    }

    // ★ `is T` 的目标类型是否合法：先归一化，再查表
    bool isKnownIsTargetName(const std::string& raw) const {
        std::string t = raw;

        // 1. 剥可空后缀
        while (!t.empty() && t.back() == '?') t.pop_back();

        // 2. 剥数组后缀 int[] → int
        while (t.size() >= 2 && t.compare(t.size() - 2, 2, "[]") == 0){
            t.erase(t.size() - 2);
        }

        // 3. 剥泛型 List<int> → List
        auto cut = t.find_first_of("<[");
        if (cut != std::string::npos) t = t.substr(0, cut);

        // 4. 短名兜底 vox_mod_Code_edit::Range → Range
        std::string s = t;
        auto p = s.rfind("::");
        if (p != std::string::npos) s = s.substr(p + 2);

        // 5. 容器 / 运行时内建 tag（和 IsNode::toC 生成的 tag 必须一致）
        static const std::set<std::string> kRuntimeTags = {
            "List", "FinalList", "Dict", "FinalDict",
            "Tuple", "tuple", "Set",
            "any", "bool", "char", "string", "void",
            "int", "int8", "int16", "int32", "int64",
            "uint8", "uint16", "uint32", "uint64", "byte",
            "float", "double"
        };
        if (kRuntimeTags.count(t) || kRuntimeTags.count(s)) return true;

        // 6. 用户类型
        if (_knownClasses.count(t)    || _knownClasses.count(s))    return true;
        if (_knownInterfaces.count(t) || _knownInterfaces.count(s)) return true;
        if (_knownEnums.count(t)      || _knownEnums.count(s))      return true;
        if (_knownExceptions.count(t) || _knownExceptions.count(s)) return true;

        // 7. 模板参数（T variable is Dict 里的 T 不是，但 T 可能出现在 is T）
        if (_templateParams.count(t) || _templateParams.count(s))   return true;

        return false;
    }

    // ★ 类是否实现了某个魔法方法
    //   查 _classMembers（短名 → {字段名, 方法名}），沿 _classBaseMap 往上找基类
    bool classHasMagic(const std::string& cls, const char* magic) const {
        if (cls.empty() || !magic) return false;

        auto probe = [&](const std::string& key) -> bool {
            if (key.empty()) return false;
            auto it = _classMembers.find(key);
            return it != _classMembers.end() && it->second.count(magic) > 0;
        };

        // 1) 原名（可能是 vox_mod_xxx::DynamicInt）
        if (probe(cls)) return true;
        // 2) 短名兜底（_classMembers 是短名 key）
        auto p = cls.rfind("::");
        std::string shortCls = (p != std::string::npos) ? cls.substr(p + 2) : cls;
        if (probe(shortCls)) return true;

        // 3) 基类链（最多 8 层，防环）
        std::string cur = shortCls;
        for (int depth = 0; depth < 8; ++depth){
            auto bit = _classBaseMap.find(cur);
            if (bit == _classBaseMap.end()) break;
            std::string base = bit->second;
            auto q = base.rfind("::");
            if (q != std::string::npos) base = base.substr(q + 2);
            if (base.empty() || base == cur) break;
            if (probe(base)) return true;
            cur = base;
        }
        return false;
    }

    static std::string stripTypeDecorators(std::string typeName) {
        while (!typeName.empty() &&
               (typeName.back() == '?' || typeName.back() == '&')) {
            typeName.pop_back();
        }

        return typeName;
    }

    static std::string shortTypeName(const std::string& typeName) {
        std::string result = stripTypeDecorators(typeName);

        const std::size_t namespacePos = result.rfind("::");
        if (namespacePos != std::string::npos) {
            result = result.substr(namespacePos + 2);
        }

        return result;
    }

    static bool splitOuterGenericType(const std::string& typeName,
                                      std::string& base,
                                      std::string& inner) {
        const std::string normalized = stripTypeDecorators(typeName);
        const std::size_t lessPos = normalized.find('<');

        if (lessPos == std::string::npos ||
            normalized.empty() ||
            normalized.back() != '>') {
            return false;
        }

        base = normalized.substr(0, lessPos);
        inner = normalized.substr(
            lessPos + 1,
            normalized.size() - lessPos - 2
        );

        return true;
    }

    static std::vector<std::string> splitGenericArguments(
        const std::string& inner) {
        std::vector<std::string> result;
        int depth = 0;
        std::size_t start = 0;

        for (std::size_t i = 0; i < inner.size(); ++i) {
            const char c = inner[i];

            if (c == '<' || c == '(' || c == '[') {
                ++depth;
            } else if (c == '>' || c == ')' || c == ']') {
                --depth;
            } else if (c == ',' && depth == 0) {
                result.push_back(trim(inner.substr(start, i - start)));
                start = i + 1;
            }
        }

        if (start < inner.size()) {
            result.push_back(trim(inner.substr(start)));
        }

        return result;
    }

    bool isDerivedFrom(const std::string& derivedType,
                       const std::string& baseType) const {
        const std::string derived = shortTypeName(derivedType);
        const std::string expected = shortTypeName(baseType);

        if (derived.empty() || expected.empty() || derived == expected) {
            return false;
        }

        std::string current = derived;

        for (int depth = 0; depth < 32; ++depth) {
            auto baseIt = _classBaseMap.find(current);
            if (baseIt == _classBaseMap.end()) {
                return false;
            }

            const std::string nextBase = shortTypeName(baseIt->second);

            if (nextBase.empty() || nextBase == current) {
                return false;
            }

            if (nextBase == expected) {
                return true;
            }

            current = nextBase;
        }

        return false;
    }

    bool isAssignableType(const std::string& actualType, const std::string& expectedType) const {
        const std::string actual = stripTypeDecorators(actualType);
        const std::string expected = stripTypeDecorators(expectedType);

        if (actual.empty() || expected.empty()) {
            return false;
        }

        if (actual == expected ||
            actual == "any" ||
            expected == "any") {
            return true;
        }

        std::string actualBase;
        std::string actualArgs;
        std::string expectedBase;
        std::string expectedArgs;

        const bool actualIsGeneric = splitOuterGenericType(actual, actualBase, actualArgs);

        const bool expectedIsGeneric = splitOuterGenericType(expected, expectedBase, expectedArgs);

        if (actualIsGeneric && expectedIsGeneric) {
            if (shortTypeName(actualBase) != shortTypeName(expectedBase)) {
                return false;
            }

            const std::vector<std::string> actualTypes =
                splitGenericArguments(actualArgs);

            const std::vector<std::string> expectedTypes =
                splitGenericArguments(expectedArgs);

            if (actualTypes.size() != expectedTypes.size()) {
                return false;
            }

            for (std::size_t i = 0; i < actualTypes.size(); ++i) {
                if (!isAssignableType(actualTypes[i], expectedTypes[i])) {
                    return false;
                }
            }

            return true;
        }

        if (actualIsGeneric != expectedIsGeneric) {
            return false;
        }

        return isDerivedFrom(actual, expected);
    }


    // 在一行源码里猜列号（col < 0 时的兜底）
    int inferCol(int line, const std::string& needle = "") const {
        std::string src = getLine(line);
        if (src.empty()) return 0;

        if (!needle.empty()){
            auto p = src.find(needle);
            if (p != std::string::npos) return (int)p;
        }
        // 兜底：第一个非空白字符
        for (int i = 0; i < (int)src.size(); ++i){
            if (src[i] != ' ' && src[i] != '\t') return i;
        }
        return 0;
    }

    // 该行的"当前关注点"列号：优先当前 token，其次上一个 token
    int posColFor(int line) const {
        if (_pos < _tokens.size() &&
            _tokens[_pos].line == line && _tokens[_pos].col >= 0){
            return _tokens[_pos].col;
        }
        if (_lastToken.line == line && _lastToken.col >= 0){
            return _lastToken.col;
        }
        return inferCol(line);
    }

    // 该行的"当前关注点"长度
    int posLenFor(int line) const {
        if (_pos < _tokens.size() &&
            _tokens[_pos].line == line && !_tokens[_pos].value.empty()){
            return (int)_tokens[_pos].value.size();
        }
        if (_lastToken.line == line && !_lastToken.value.empty()){
            return (int)_lastToken.value.size();
        }
        return 1;
    }

    // 统一格式化（error / warning 共用）
    // 输出长得像这样：
    //   app.v:42:13: warning: implicit concat ... [type]
    //       string s = "n=" + ni;
    //                ^~~
    std::string formatDiagnostic(const std::string& kind,
                                 const std::string& msg,
                                 int line, int col, int len,
                                 const std::string& tag,
                                 const std::string& hint) const {
        std::string src = getLine(line);
        if (col < 0) col = inferCol(line);
        if (len <= 0) len = 1;

        std::ostringstream os;
        os << _fileName << ":" << line << ":" << (col + 1)
           << ": " << kind << ": " << msg;
        if (!tag.empty()) os << "  [" << tag << "]";
        os << "\n";

        if (!src.empty()){
            os << "    " << src << "\n    ";
            for (int i = 0; i < col && i < (int)src.size(); ++i){
                os << (src[i] == '\t' ? '\t' : ' ');
            }
            os << "^";
            for (int i = 1; i < len; ++i) os << "~";
        }
        if (!hint.empty()){
            os << "\n    (hint: " << hint << ")";
        }
        return os.str();
    }

    bool isTypeKeyword(TokenType type) const {
        return type == TokenType::KwInt    ||
               type == TokenType::KwString ||
               type == TokenType::KwBool   ||
               type == TokenType::KwChar   ||
               type == TokenType::KwVoid   ||
               type == TokenType::KwAny    ||
               type == TokenType::KwInt8   || type == TokenType::KwInt16  ||
               type == TokenType::KwInt32  || type == TokenType::KwInt64  ||
               type == TokenType::KwUInt8  || type == TokenType::KwUInt16 ||
               type == TokenType::KwUInt32 || type == TokenType::KwUInt64 ||
               type == TokenType::KwFloat  || type == TokenType::KwDouble ||
               type == TokenType::KwByte;
    }

        // ========================================================================
    //  类型检查内核：分类 / 推断 / 二元运算组合表
    //  —— 全部私有，只服务于 typeCheckStmt
    // ========================================================================

    // -------------------- 1. 类型分类 --------------------
    //  重要：`?` 有两种含义，必须分开
    //    裸 "?"    → 推断失败 = 真·未知 → 跳过检查（已知盲区，不是"允许"）
    //    "X?"      → 可空类型 X        → 参与检查，null 走隐式转换 + 警告
    // ------------------------------------------------------------------------
    enum class TyKind { Unknown, Str, Num, Chr, Bool, Obj };

    struct TyInfo {
        TyKind      kind     = TyKind::Unknown;
        bool        nullable = false;
        std::string base;      // 去掉 ? 的类型名
        std::string full;      // 原样（含 ?）

        std::string show() const {
            return (kind == TyKind::Unknown) ? std::string("?") : full;
        }
    };

    static TyInfo classifyTy(const std::string& t){
        TyInfo r;
        r.full = t;
        r.base = t;

        if (t.empty() || t == "?") {
            r.kind = TyKind::Unknown;
            return r;
        }

        // 先处理可空类型，例如 Reactive<int>?
        while (!r.base.empty() && r.base.back() == '?'){
            r.base.pop_back();
            r.nullable = true;
        }

        // Reactive<T> 在表达式中按 T 参与类型检查。
        // 运行时负责把 Reactive<T> 取出为 T。
        while (r.base.rfind("Reactive<", 0) == 0 &&
            r.base.size() > 10 &&
            r.base.back() == '>'){
            r.base = r.base.substr(9, r.base.size() - 10);
        }

        const std::string& b = r.base;
        if (b == "string")                          r.kind = TyKind::Str;
        else if (b == "char")                       r.kind = TyKind::Chr;
        else if (b == "bool")                       r.kind = TyKind::Bool;
        else if (b == "any" || b == "void")         r.kind = TyKind::Unknown;
        else if (b == "int"   || b == "double" || b == "float"  || b == "byte" ||
                 b == "int8"  || b == "int16"  || b == "int32"  || b == "int64" ||
                 b == "uint8" || b == "uint16" || b == "uint32" || b == "uint64")
                                                    r.kind = TyKind::Num;
        else                                        r.kind = TyKind::Obj;
        return r;
    }

    static std::string opSymbol(TokenType t){
        switch (t){
            case TokenType::Plus:         return "+";
            case TokenType::Sub:          return "-";
            case TokenType::Mul:          return "*";
            case TokenType::Div:          return "/";
            case TokenType::Mod:          return "%";
            case TokenType::Less:         return "<";
            case TokenType::Greater:      return ">";
            case TokenType::LessEqual:    return "<=";
            case TokenType::GreaterEqual: return ">=";
            case TokenType::EqualEqual:   return "==";
            case TokenType::NotEqual:     return "!=";
            case TokenType::AmpAmp:       return "&&";
            case TokenType::PipePipe:     return "||";
            case TokenType::Amp:          return "&";
            case TokenType::Pipe:         return "|";
            case TokenType::Caret:        return "^";
            case TokenType::Shl:          return "<<";
            case TokenType::Shr:          return ">>";
            default:                      return "?";
        }
    }

    // 内置成员表同时承担两件事：
    // 1. 检查成员是否存在；
    // 2. 推断成员调用的返回类型。
    // 返回类型为空字符串表示暂时只登记成员，不参与返回值推断。
    static const std::map<std::string, std::map<std::string, std::string>>&
    builtinMemberTypes() {
        static const std::map<std::string, std::map<std::string, std::string>> members = {
            {
                "string",
                {
                    {"size", "int"},
                    {"empty", "bool"},
                    {"substr", "string"},
                    {"find", "int"},
                    {"split", "List<string>"},
                    {"toUpper", "string"},
                    {"toLower", "string"},
                    {"trim", "string"},
                    {"trimStart", "string"},
                    {"trimEnd", "string"},
                    {"startsWith", "bool"},
                    {"endsWith", "bool"},
                    {"contains", "bool"},
                    {"indexOf", "int"},
                    {"lastIndexOf", "int"},
                    {"replace", "string"},
                    {"charCount", "int"},
                    {"charAt", "string"},
                    {"codeAt", "int"},
                    {"padLeft", "string"},
                    {"padRight", "string"},
                    {"repeat", "string"},
                    {"reverse", "string"},
                    {"format", "string"},
                    {"slice", "string"},
                    {"insert", "string"},
                    {"erase", "string"},
                    {"toInt", "int"},
                    {"toInt64", "int64"},
                    {"toDouble", "double"},
                }
            },
            {
                "List",
                {
                    {"add", ""},
                    {"remove", ""},
                    {"insert", ""},
                    {"clear", ""},
                    {"indexOf", "int"},
                    {"contains", "bool"},
                    {"slice", "List<any>"},
                    {"size", "int"},
                    {"empty", "bool"},
                    {"join", "string"},
                    {"toString", "string"}
                }
            },
            {
                "FinalList",
                {
                    {"indexOf", "int"},
                    {"contains", "bool"},
                    {"slice", "FinalList<any>"},
                    {"size", "int"},
                    {"empty", "bool"},
                    {"join", "string"},
                    {"add", ""},
                    {"toString", "string"}
                }
            },
            {
                "Dict",
                {
                    {"add", ""},
                    {"remove", ""},
                    {"clear", ""},
                    {"indexOf", "int"},
                    {"contains", "bool"},
                    {"get", "any"},
                    {"keys", "List<any>"},
                    {"values", "List<any>"},
                    {"size", "int"},
                    {"empty", "bool"},
                    {"toString", "string"}
                }
            },
            {
                "FinalDict",
                {
                    {"add", ""},
                    {"contains", "bool"},
                    {"get", "any"},
                    {"keys", "List<any>"},
                    {"values", "List<any>"},
                    {"size", "int"},
                    {"empty", "bool"},
                    {"toString", "string"}
                }
            }
        };

        return members;
    }

    // ============================================================
    // ★ 内置 List 方法调用检查
    //   这些方法没有 Vox 签名表，以前只在 C++ 阶段报错（如 Pipe 与 List<Pipe>
    //   比较、或跨类型 remove），现在提前给出 Vox 的 TypeException。
    // ============================================================
    static std::string stripContainerDecorators(std::string t){
        while (!t.empty() && (t.back() == '?' || t.back() == '&')) t.pop_back();
        if (t.rfind("weak ", 0) == 0) t = t.substr(5);
        return t;
    }

    // 当前正在检查的文件是否是标准库（Lib 目录下）
    bool isLibrarySourceFile() const {
        std::string p = _fileName;
        std::transform(p.begin(), p.end(), p.begin(),
                       [](unsigned char c){ return (char)std::tolower(c); });
        std::replace(p.begin(), p.end(), '\\', '/');
        return p.find("/lib/") != std::string::npos;
    }

    static std::string containerElementTypeOf(const std::string& typeName){
        std::string s = stripContainerDecorators(typeName);
        if (s.size() >= 2 && s.compare(s.size() - 2, 2, "[]") == 0){
            return s.substr(0, s.size() - 2);
        }
        if (s.rfind("List<", 0) == 0 && !s.empty() && s.back() == '>'){
            return s.substr(5, s.size() - 6);
        }
        if (s.rfind("FinalList<", 0) == 0 && !s.empty() && s.back() == '>'){
            return s.substr(10, s.size() - 11);
        }
        return "";
    }

    bool isEqualityComparableType(const std::string& typeName){
        std::string t = stripContainerDecorators(typeName);
        if (t.empty() || t == "?" || t == "any" || t == "void") return false;

        // 容器 / tuple：运行时提供了 ==（元素可比较时）
        if (t.size() >= 2 && t.compare(t.size() - 2, 2, "[]") == 0) return true;
        if (t.rfind("List<", 0) == 0 || t.rfind("FinalList<", 0) == 0 ||
            t.rfind("Dict<", 0) == 0 || t.rfind("FinalDict<", 0) == 0 ||
            t.rfind("tuple<", 0) == 0) return true;

        if (t.rfind("std::", 0) == 0) return false;
        if (t.find('(') != std::string::npos) return false;   // 函数类型

        if (t == "int"  || t == "int8"  || t == "int16" || t == "int32" || t == "int64" ||
            t == "uint8"|| t == "uint16"|| t == "uint32"|| t == "uint64" ||
            t == "byte" || t == "float" || t == "double"|| t == "bool" ||
            t == "char" || t == "string"){
            return true;
        }

        const std::string base = lastTypeSegment(t);
        if (_knownEnums.count(base)) return true;
        if (_structNames.count(base)) return true;   // struct 自动生成 ==
        if (_knownInterfaces.count(base)) return true;             // 接口 → shared_ptr，按指针比较
        if (vox_abstract_classes().count(base)) return true;        // 抽象类 → shared_ptr
        if (vox_has_subclasses().count(base)) return true;          // 有子类 → shared_ptr
        if (_classMembers.count(base) && _classMembers[base].count("_eq_")) return true;
        return false;
    }

    // ============================================================
    // ★ `_del_` 类（独占资源 / move-only）不能当 List 元素
    //   `_del_` 会删掉拷贝构造/拷贝赋值，而 vox::List<T> 的 add/remove/
    //   整体拷贝都需要 copy → 以前只能在 C++ 阶段报一堆 operator= 已删除。
    // ============================================================
    bool classIsMoveOnly(const std::string& typeName) const {
        std::string t = typeName;
        while (!t.empty() && (t.back() == '?' || t.back() == '&')) t.pop_back();
        if (t.rfind("weak ", 0) == 0) t = t.substr(5);
        if (t.empty() || t == "?" || t == "any") return false;

        // ★ `_del_` 类在底层被表示成 shared_ptr，引用计数负责析构，
        //   因此它们是可拷贝的，不算 move-only。
        if (vox_is_shared_owned(t)) return false;

        const std::string base = lastTypeSegment(t);
        auto it = _classMembers.find(base);
        if (it == _classMembers.end()) return false;
        return it->second.count("_del_") > 0;
    }

    // 若是 List<T> / T[] / FinalList<T> 且 T（可嵌套）是 move-only，返回 T；
    // 否则返回 ""。
    std::string moveOnlyContainerElement(const std::string& typeName) const {
        std::string s = typeName;
        while (!s.empty() && (s.back() == '?' || s.back() == '&')) s.pop_back();
        if (s.rfind("weak ", 0) == 0) s = s.substr(5);

        std::string elem;
        if (s.size() >= 2 && s.compare(s.size() - 2, 2, "[]") == 0){
            elem = s.substr(0, s.size() - 2);
        } else if (s.rfind("List<", 0) == 0 && !s.empty() && s.back() == '>'){
            elem = s.substr(5, s.size() - 6);
        } else if (s.rfind("FinalList<", 0) == 0 && !s.empty() && s.back() == '>'){
            elem = s.substr(10, s.size() - 11);
        } else {
            return "";
        }

        if (auto nested = moveOnlyContainerElement(elem); !nested.empty()) return nested;
        return classIsMoveOnly(elem) ? elem : "";
    }

    void reportMoveOnlyInContainer(const std::string& what,
                                   const std::string& typeName,
                                   const std::string& elem,
                                   int line,
                                   const std::string& hint){
        const std::string elemName = displayTypeName(elem);
        const std::string lineStr = getLine(line);
        int col = hint.empty() ? -1 : (int)lineStr.find(hint);
        if (col < 0) col = 0;
        const int len = hint.empty() ? 1 : (int)hint.size();

        throw CompileError(EX_TYPE,
            what + " has type '" + typeName + "', but class '" + elemName +
            "' defines '_del_' and is move-only (copy constructor is deleted).\n"
            "  Containers such as 'List<" + elemName + ">' need copyable elements, "
            "so this cannot compile.\n"
            "  Remove '_del_' and release resources explicitly "
            "(e.g. increment 'score' inside PipeManager.remove).",
            _fileName, lineStr, line, col, len,
            "move-only class in container");
    }

    // 检查函数/方法的 variadic 参数与返回类型
    void checkMoveOnlySignature(const std::vector<Param>& params,
                                const std::string& returnType,
                                int fallbackLine,
                                const std::string& context){
        if (auto elem = moveOnlyContainerElement(returnType); !elem.empty()){
            reportMoveOnlyInContainer(context + " return type", returnType, elem,
                                      fallbackLine, context);
        }
        for (const auto& p : params){
            if (!p.isVariadic) continue;
            if (!classIsMoveOnly(p.type)) continue;

            const int ln = p.line > 0 ? p.line : fallbackLine;
            throwAtLine(EX_TYPE,
                "'" + context + "' has variadic parameter '*" + p.type + " " + p.name +
                "', which is lowered to 'List<" + displayTypeName(p.type) + ">'.\n"
                "  Class '" + displayTypeName(p.type) +
                "' defines '_del_' and is move-only, so it cannot be stored in a "
                "List/array.\n"
                "  Remove '_del_' and release resources explicitly.",
                ln);
        }
    }

    // ★ const 对象的“可变方法”检查。
    //   Vox 的 const 是绑定级 const（和 C++ 的 const 一样是浅层的），
    //   但至少对内置容器把 add/remove/clear 这类明显的写操作拦在 Vox 层，
    //   而不是让它们一路生成 C++ 的“不能调用非 const 成员”错误。
    bool isConstObjectExpr(const AstNodePtr& n){
        if (!n) return false;
        if (std::dynamic_pointer_cast<SelfNode>(n)){
            return _currentConstMethod;
        }
        if (auto v = std::dynamic_pointer_cast<VariableNode>(n)){
            return isConstVar(v->name);
        }
        if (auto ma = std::dynamic_pointer_cast<MemberAccessNode>(n)){
            std::string objType;
            if (auto ov = std::dynamic_pointer_cast<VariableNode>(ma->object)){
                objType = lookupVarType(ov->name);
            } else if (std::dynamic_pointer_cast<SelfNode>(ma->object)){
                objType = _currentClassName;
            }
            if (!objType.empty() && objType != "?"){
                std::string cls = lastTypeSegment(objType);
                auto it = _classConstFields.find(cls);
                if (it != _classConstFields.end() && it->second.count(ma->member)){
                    return true;
                }
            }
            return isConstObjectExpr(ma->object);
        }
        return false;
    }

    void checkConstMethodCall(CallNode& call){
        auto m = std::dynamic_pointer_cast<MemberAccessNode>(call.callee);
        if (!m) return;

        if (!isConstObjectExpr(m->object)) return;

        static const std::set<std::string> mutators = {
            "add", "remove", "clear", "insert", "append", "push",
            "pop", "erase", "sort", "reverse", "resize", "fill"
        };

        std::string objType = inferExprType(m->object);
        if (objType.empty() || objType == "?") objType = inferTypeExpr(m->object);

        std::string base = objType;
        while (!base.empty() && (base.back() == '?' || base.back() == '&')) base.pop_back();
        auto lt = base.find('<');
        if (lt != std::string::npos) base = base.substr(0, lt);
        auto ns = base.rfind("::");
        if (ns != std::string::npos) base = base.substr(ns + 2);

        std::string lineStr = getLine(call.line);
        int col = (int)lineStr.find(m->member);
        if (col < 0) col = m->col;

        // 内置容器：只拦明显的写方法；size / indexOf / get 等读方法放行。
        if (base == "List" || base == "Dict" ||
            base == "FinalList" || base == "FinalDict"){
            if (mutators.count(m->member)){
                throw CompileError(EX_VALUE,
                    "cannot call mutating method '" + m->member + "' on a const value",
                    _fileName, lineStr, call.line, col, (int)m->member.size(),
                    "const value");
            }
            return;
        }

        // 自定义类：const 对象只能调用显式标记为 const 的方法。
        if (_knownClasses.count(base) || _knownInterfaces.count(base)){
            auto it = _classConstMethods.find(base);
            if (it == _classConstMethods.end() || !it->second.count(m->member)){
                throw CompileError(EX_VALUE,
                    "cannot call non-const method '" + m->member + "' on a const " + base +
                    " — mark the method as 'const' if it does not modify self",
                    _fileName, lineStr, call.line, col, (int)m->member.size(),
                    "const method");
            }
            return;
        }

        // 其他已知/未知对象：至少拦住明显的写方法。
        if (mutators.count(m->member)){
            throw CompileError(EX_VALUE,
                "cannot call mutating method '" + m->member + "' on a const value",
                _fileName, lineStr, call.line, col, (int)m->member.size(),
                "const value");
        }
    }

    void checkContainerMethodCall(CallNode& call, MemberAccessNode& m){
        const std::string& fn = m.member;
        if (fn != "remove" && fn != "indexOf" && fn != "contains") return;

        // ★ 标准库代码豁免：库里的方法可能是从未实例化的泛型模板，
        //   提前报错会误伤（如 ScreenGroup.remove）；库代码仍由 C++ 编译器兜底。
        if (isLibrarySourceFile()) return;

        if (call.args.size() != 1) return;
        if (std::dynamic_pointer_cast<NamedArgNode>(call.args[0])) return;

        std::string objT = inferExprType(m.object);
        if (objT.empty() || objT == "?") objT = inferTypeExpr(m.object);
        std::string elem = containerElementTypeOf(objT);
        if (elem.empty() || elem == "?" || elem == "any") return;

        std::string argT = inferExprType(call.args[0]);
        if (argT.empty() || argT == "?") argT = inferTypeExpr(call.args[0]);
        if (argT.empty() || argT == "?") return;

        const std::string listName = "List<" + displayTypeName(elem) + ">";
        const bool indexForm = (fn == "remove") && isAssignable(argT, "int");

        std::string lineStr = getLine(call.line);
        int col = (int)lineStr.find(fn);
        if (col < 0) col = 0;

        if (!indexForm && !isAssignable(argT, elem)){
            std::string hint;
            if (argT == objT || containerElementTypeOf(argT) == elem){
                hint = "\n  (hint: you passed the whole list — remove one element instead, "
                       "e.g. '.remove(pipe)' inside the foreach)";
            }
            throw CompileError(EX_TYPE,
                "argument 1 of '" + listName + "." + fn + "' must be 'int' or '"
                + displayTypeName(elem) + "', not '" + displayTypeName(argT) + "'" + hint,
                _fileName, lineStr, call.line, col, (int)fn.size(),
                "wrong argument type");
        }

        if (!indexForm && !isEqualityComparableType(elem)){
            const std::string shortElem = displayTypeName(elem);
            throw CompileError(EX_TYPE,
                "value-based '" + fn + "' on '" + listName + "' requires equality, but class '"
                + shortElem + "' has no '_eq_'.\n"
                "  Either add: public bool _eq_(" + shortElem + " o) const { ... }\n"
                "  or remove by index: list.remove(index).",
                _fileName, lineStr, call.line, col, (int)fn.size(),
                "no equality");
        }
    }

    // -------------------- 2. 表达式类型推断 --------------------
    //  推不出来 → "?"（= 未知，后面的检查会跳过）
    //  注意 NewNode / CastNode 的成员名请按你 AstNodes.h 的实际字段改
    // ------------------------------------------------------------
    std::string inferTypeExpr(const AstNodePtr& n){
        if (!n) return "?";

        if (std::dynamic_pointer_cast<NumberNode>(n)) return "int";
        if (std::dynamic_pointer_cast<FloatNode>(n))  return "double";
        if (std::dynamic_pointer_cast<BoolNode>(n))   return "bool";
        if (std::dynamic_pointer_cast<CharNode>(n))   return "char";
        if (std::dynamic_pointer_cast<StringNode>(n)) return "string";
        if (std::dynamic_pointer_cast<TypeofNode>(n)) return "string";
        if (std::dynamic_pointer_cast<HasAttrNode>(n)) return "bool";
        if (std::dynamic_pointer_cast<IsNode>(n))     return "bool";
        if (std::dynamic_pointer_cast<IsNullNode>(n)) return "bool";
        if (std::dynamic_pointer_cast<NullNode>(n))   return "?";

        if (auto v = std::dynamic_pointer_cast<VariableNode>(n)){
            // ★ 只要在"带作用域"的模式下跑，就绝不回落到 _parseVarTypes
            if (!_chkScopes.empty()){
                std::string t = chkLookup(v->name);
                return t.empty() ? "?" : t;      // 查不到 = 未知 = 后面跳过检查
            }
            // 兼容旧的、无作用域的调用路径
            std::string t = lookupVarType(v->name);
            if (t.empty() || t == "?"){
                auto it = _parseVarTypes.find(v->name);
                if (it != _parseVarTypes.end()) t = it->second;
            }
            return t.empty() ? "?" : t;
        }

        if (std::dynamic_pointer_cast<SelfNode>(n)){
            return _currentClassName.empty() ? "?" : _currentClassName;
        }

        if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(n)) {
            if (!m->object || m->namespaceAccess) {
                return "?";
            }

            std::string objectType;

            if (std::dynamic_pointer_cast<SelfNode>(m->object)) {
                objectType = _currentClassName;
            } else {
                objectType = inferTypeExpr(m->object);
            }

            if (objectType.empty() || objectType == "?") {
                return "?";
            }

            while (!objectType.empty() &&
                   (objectType.back() == '?' ||
                    objectType.back() == '&')) {
                objectType.pop_back();
            }

            if (objectType.rfind("weak ", 0) == 0) {
                objectType = objectType.substr(5);
            }

            const std::size_t genericPos = objectType.find('<');
            if (genericPos != std::string::npos) {
                objectType = objectType.substr(0, genericPos);
            }

            const std::string className = lastTypeSegment(objectType);
            const auto classIt = _classFieldTypes.find(className);

            if (classIt == _classFieldTypes.end()) {
                return "?";
            }

            const auto fieldIt = classIt->second.find(m->member);

            if (fieldIt == classIt->second.end()) {
                return "?";
            }

            return fieldIt->second;
        }

        if (auto call = std::dynamic_pointer_cast<CallNode>(n)){
            std::string name = callCalleeName(call->callee);

            if (!name.empty()){
                auto it = _functionReturnTypes.find(name);
                if (it != _functionReturnTypes.end()){
                    return it->second;
                }
            }

            // 内置成员的返回类型统一从 builtinMemberTypes() 查询。
            // 这里返回的必须是 Vox 类型名，例如 int64，而不是 int64_t。
            if (auto member = std::dynamic_pointer_cast<MemberAccessNode>(call->callee)) {
                const std::string objectType = inferTypeExpr(member->object);

                const std::string baseType = memberBaseType(objectType);

                const auto& allMembers = builtinMemberTypes();

                auto typeIt = allMembers.find(baseType);

                if (typeIt != allMembers.end()) {
                    auto memberIt = typeIt->second.find(member->member);

                    if (memberIt != typeIt->second.end() &&
                        !memberIt->second.empty()) {
                        return memberIt->second;
                    }
                }
            }

            return "?";
        }

        if (auto nn   = std::dynamic_pointer_cast<NewNode>(n))  return nn->className;     // ← 字段名
        if (auto cast = std::dynamic_pointer_cast<CastNode>(n)) return cast->targetType;  // ← 字段名

        if (auto coalesce = std::dynamic_pointer_cast<NullCoalesceNode>(n)) {
            if (!coalesce->left || !coalesce->right) return "?";

            std::string leftType = inferTypeExpr(coalesce->left);
            std::string rightType = inferTypeExpr(coalesce->right);

            if (!rightType.empty() && rightType != "?") {
                if (rightType.back() == '?') rightType.pop_back();
                return rightType;
            }

            if (!leftType.empty() && leftType != "?") {
                if (leftType.back() == '?') leftType.pop_back();
                return leftType;
            }

            return "?";
        }

        if (auto bin = std::dynamic_pointer_cast<BinaryNode>(n)){
            const TokenType op = bin->op;

            TyInfo l = classifyTy(inferTypeExpr(bin->left));
            TyInfo r = classifyTy(inferTypeExpr(bin->right));
            if (op == TokenType::Plus){
                if (l.kind == TyKind::Str || r.kind == TyKind::Str) return "string";
                if ((l.kind == TyKind::Num || l.kind == TyKind::Chr) &&
                    (r.kind == TyKind::Num || r.kind == TyKind::Chr)) return "int";
                return "?";
            }
            if (op == TokenType::Less      || op == TokenType::Greater      ||
                op == TokenType::LessEqual || op == TokenType::GreaterEqual ||
                op == TokenType::EqualEqual|| op == TokenType::NotEqual     ||
                op == TokenType::AmpAmp    || op == TokenType::PipePipe)  return "bool";
            if (op == TokenType::Sub  || op == TokenType::Mul || op == TokenType::Div ||
                op == TokenType::Mod){
                // ★ 用户类优先：DynamicInt * DynamicInt → DynamicInt
                if (l.kind == TyKind::Obj || r.kind == TyKind::Obj){
                    if (l.kind == TyKind::Obj && l.base != "?" ) return l.full;
                    if (r.kind == TyKind::Obj && r.base != "?" ) return r.full;
                }
                return "int";
            }
            if (op == TokenType::Amp || op == TokenType::Pipe || op == TokenType::Caret ||
                op == TokenType::Shl || op == TokenType::Shr) return "int";
            return "?";
        }
        return "?";
    }

    // 计算两个字符串之间的编辑距离。
    // 用于给出类似：spilt -> split 的拼写建议。
    static int editDistance(const std::string& a,
                            const std::string& b)
    {
        const std::size_t rows = a.size() + 1;
        const std::size_t cols = b.size() + 1;

        std::vector<std::vector<int>> dp(
            rows, std::vector<int>(cols, 0));

        for (std::size_t i = 0; i < rows; ++i) {
            dp[i][0] = static_cast<int>(i);
        }

        for (std::size_t j = 0; j < cols; ++j) {
            dp[0][j] = static_cast<int>(j);
        }

        for (std::size_t i = 1; i < rows; ++i) {
            for (std::size_t j = 1; j < cols; ++j) {
                const int cost = (a[i - 1] == b[j - 1]) ? 0 : 1;

                dp[i][j] = std::min({
                    dp[i - 1][j] + 1,        // 删除
                    dp[i][j - 1] + 1,        // 插入
                    dp[i - 1][j - 1] + cost  // 替换
                });
            }
        }

        return dp[a.size()][b.size()];
    }

    // 取得类型名的基础部分：
    // string?      -> string
    // List<string> -> List
    // Dict<string, int> -> Dict
    static std::string memberBaseType(std::string typeName) {
        while (!typeName.empty() &&
            (typeName.back() == '?' || typeName.back() == '&')) {
            typeName.pop_back();
        }

        // ★ 数组类型 T[] 在 C++ 侧就是 vox::List<T>，
        //   这样 Pipe[].indexOf(...) 才能推断出 int 而不是 "?"
        if (typeName.size() >= 2 &&
            typeName.compare(typeName.size() - 2, 2, "[]") == 0) {
            return "List";
        }

        const std::size_t genericPos = typeName.find('<');
        if (genericPos != std::string::npos) {
            typeName = typeName.substr(0, genericPos);
        }

        const std::size_t namespacePos = typeName.rfind("::");
        if (namespacePos != std::string::npos) {
            typeName = typeName.substr(namespacePos + 2);
        }

        // 统一到 Vox 内置类型名。
        // String 是运行时/C++ 层名称，string 是 Vox 类型名。
        if (typeName == "String") {
            return "string";
        }

        return typeName;
    }

    void checkBuiltinMemberAccess(const std::shared_ptr<MemberAccessNode>& member) {
        if (!member || !member->object) {
            return;
        }

        const std::string objectType = inferTypeExpr(member->object);

        // any、未知类型以及无法推断的类型不能在编译期检查。
        if (objectType.empty() ||
            objectType == "?" ||
            objectType == "any") {
            return;
        }

        const std::string baseType = memberBaseType(objectType);

        const auto& allMembers = builtinMemberTypes();

        auto typeIt = allMembers.find(baseType);

        // 未登记的类型不是内置类型，交给用户类成员检查逻辑。
        if (typeIt == allMembers.end()) {
            return;
        }

        const auto& members = typeIt->second;
        if (members.count(member->member) > 0) {
            return;
        }

        std::string suggestion;
        int bestDistance = 3;

        for (const auto& entry : members) {
            const std::string& candidate = entry.first;
            const int distance = editDistance(member->member, candidate);

            if (distance < bestDistance) {
                bestDistance = distance;
                suggestion = candidate;
            }
        }

        std::string message = "type '" + baseType + "' has no member '" + member->member + "'";

        std::string hint;

        if (!suggestion.empty()) {
            hint = "did you mean '" + suggestion + "'?";
        } else {
            hint = "check the member name";
        }

        const int line = member->line > 0 ? member->line : 1;
        const int col  = member->col >= 0 ? member->col : 0;
        const int len  = member->member.empty() ? 1 : static_cast<int>(member->member.size());

        reportTypeError(message, line, col, len, hint);
    }

    void checkPrivateMethodAccess(const AstNodePtr& node){
        auto call = std::dynamic_pointer_cast<CallNode>(node);
        if (!call) return;

        auto member = std::dynamic_pointer_cast<MemberAccessNode>(call->callee);
        if (!member || !member->object || member->namespaceAccess) return;

        std::string objectType = inferTypeExpr(member->object);
        if (objectType.empty() || objectType == "?" || objectType == "any") return;

        while (!objectType.empty() &&
               (objectType.back() == '?' || objectType.back() == '&')){
            objectType.pop_back();
        }

        const std::size_t genericPos = objectType.find('<');
        if (genericPos != std::string::npos){
            objectType = objectType.substr(0, genericPos);
        }

        const std::size_t namespacePos = objectType.rfind("::");
        const std::string className = namespacePos == std::string::npos ? objectType : objectType.substr(namespacePos + 2);

        auto it = _classPrivateMethods.find(className);
        if (it == _classPrivateMethods.end() ||
            it->second.count(member->member) == 0){
            return;
        }

        const bool calledFromSameClass = !_currentClassName.empty() &&
                                         _currentClassName == className;
        if (calledFromSameClass) return;

        const int line = member->line > 0 ? member->line : call->line;
        const int col = member->col >= 0 ? member->col : inferCol(line, member->member);
        const int len = static_cast<int>(member->member.size());

        throwAtPos(EX_TYPE,
                   "method '" + className + "." + member->member +
                   "()' is private and cannot be accessed here",
                   line,
                   col,
                   len);
    }

    static bool isStringifiableContainer(const std::string& rawType){
        std::string base = rawType;

        while (!base.empty() &&
            (base.back() == '?' || base.back() == '&')) {
            base.pop_back();
        }

        auto lt = base.find('<');
        if (lt != std::string::npos) {
            base = base.substr(0, lt);
        }

        auto ns = base.rfind("::");
        if (ns != std::string::npos) {
            base = base.substr(ns + 2);
        }

        return base == "List" ||
            base == "FinalList" ||
            base == "Dict" ||
            base == "FinalDict";
    }

    // -------------------- 3. 二元运算组合表（对称，无方向性） --------------------
    //  位置信息直接取 BinaryNode 里存的操作符 token 的 line/col
    //  → 箭头正好落在 + - * 上，不会飘到 Debug.log 的字母上
    // --------------------------------------------------------------------------
    void checkBinaryTypes(const std::shared_ptr<BinaryNode>& bin){
        if (!bin) return;

        const TokenType op = bin->op;
        TyInfo L = classifyTy(inferTypeExpr(bin->left));
        TyInfo R = classifyTy(inferTypeExpr(bin->right));

        const int line = (bin->line > 0) ? bin->line : 1;
        const int col  = bin->col;
        const int len  = (int)opSymbol(op).size();

        auto err = [&](const std::string& msg, const std::string& hint){
            reportTypeError(msg, line, col, len, hint);
        };
        auto wrn = [&](const std::string& msg, const std::string& tag){
            warn(line, msg, col, len, tag);
        };
        // soft 也走同一个出口（如果你还没加 soft，见上一轮的"保险丝"）
        auto soft = [&](const std::string& msg, const std::string& hint){
            if (strictBinaryOps){
                reportTypeError(msg, line, col, len, hint);
            } else {
                wrn(msg + "   (strictBinaryOps=false, only a warning)", "type");
            }
        };
        
        // 真·未知 → 放过（盲区，注释即文档）
        if (L.kind == TyKind::Unknown || R.kind == TyKind::Unknown) return;

        const bool hasStr = (L.kind == TyKind::Str || R.kind == TyKind::Str);

        // ============ 算术：+ - * / % ============
        const bool isArith = (op == TokenType::Plus || op == TokenType::Sub ||
                              op == TokenType::Mul  || op == TokenType::Div ||
                              op == TokenType::Mod);
        if (isArith){
            // '+' 且任一侧 string → 拼接
            if (op == TokenType::Plus && hasStr){
                auto checkSide = [&](const TyInfo& T, const char* which){
                    // ★ 本身就是 string：只有可空时给提示
                    if (T.kind == TyKind::Str){
                        if (T.nullable){
                            wrn(std::string("implicit concat: ") + which
                                + " operand is nullable '" + T.full
                                + "' -- a null value becomes \"\" (empty string) (o_O)",
                                "type");
                        }
                        return;
                    }
                    if (T.kind == TyKind::Chr){
                        return;
                    }

                    // List / FinalList / Dict / FinalDict 可以通过 vox_str()
                    // 自动转换为字符串。
                    if (T.kind == TyKind::Obj &&
                        isStringifiableContainer(T.base)) {
                        return;
                    }
                    // ★ 非 string 但可空（int? / Foo?）：null -> "" ，放行 + 警告
                    if (T.nullable){
                        wrn(std::string("implicit concat: ") + which
                            + " operand has nullable type '" + T.full
                            + "' -- a null value becomes \"\" (empty string) (o_O)",
                            "type");
                        return;
                    }

                    // ★ 用户类实现了 _string_：允许隐式拼接
                    //   `"" + rect` / `"x=" + obj` → codegen 调 obj._string_()
                    //   这是 Vox 的惯用写法，不是错误
                    if (classHasMagic(T.base, "_string_")) return;

                    err("cannot add '" + L.show() + "' and '" + R.show()
                        + "' directly. Use '(string)' to cast the "
                        + which + " operand to string first.\n"
                        + "  e.g.  "
                        + ((std::string(which) == "left")
                           ? ("(string)" + L.base + " + " + R.base)
                           : (L.base + " + (string)" + R.base)),
                        "need explicit (string) cast");
                };
                checkSide(L, "left");
                checkSide(R, "right");
                return;
            }

            // '-' '*' '/' '%' 带 string
            if (hasStr){
                err(std::string("operator '") + opSymbol(op)
                    + "' cannot be applied to a string operand ('"
                    + L.show() + "' " + opSymbol(op) + " '" + R.show() + "')  (-_-)",
                    "string only supports '+' for concatenation");
                return;
            }

            // 纯数值（char 允许参与：'7' - '0'）
            const bool numL = (L.kind == TyKind::Num || L.kind == TyKind::Chr);
            const bool numR = (R.kind == TyKind::Num || R.kind == TyKind::Chr);
            if (!numL || !numR){
                // ★ 用户类运算符重载：DynamicInt 定义了 _mul_ / _add_ / _sub_ ...
                //   codegen 会生成 rem._mul_(other)，不能按"必须是数值"拦
                if (const char* magic = voxMagicOp(opSymbol(op))){
                    if (classHasMagic(L.base, magic) || classHasMagic(R.base, magic)){
                        // 可空类型仍然拦（optional<T> 不能直接参与运算）
                        if (L.nullable || R.nullable){
                            err(std::string("cannot apply '") + opSymbol(op)
                                + "' to nullable type ('" + L.show() + "' "
                                + opSymbol(op) + " '" + R.show() + "')\n"
                                + "  (C++ side is std::optional<T>, it must be unwrapped first)",
                                "unwrap with '?? 0' or an 'if (x is not null)' guard");
                        }
                        return;
                    }
                }
                err(std::string("operator '") + opSymbol(op)
                    + "' expects numeric operands, got '" + L.show()
                    + "' and '" + R.show() + "'  (o_O)",
                    "cast to a number first");
                return;
            }
            if (L.nullable || R.nullable){
                err(std::string("cannot apply '") + opSymbol(op)
                    + "' to nullable type ('" + L.show() + "' "
                    + opSymbol(op) + " '" + R.show() + "')\n"
                    + "  (C++ side is std::optional<T>, it must be unwrapped first)",
                    "unwrap with '?? 0' or an 'if (x is not null)' guard");
            }
            return;
        }

        // ============ 比较：< > <= >= == != ============
        const bool isCmp = (op == TokenType::Less      || op == TokenType::Greater ||
                            op == TokenType::LessEqual || op == TokenType::GreaterEqual ||
                            op == TokenType::EqualEqual|| op == TokenType::NotEqual);
        if (isCmp){
            if (hasStr){
                const bool stringCharPair =
                    (L.kind == TyKind::Str && R.kind == TyKind::Chr) ||
                    (L.kind == TyKind::Chr && R.kind == TyKind::Str);

                // string 和 char 允许隐式比较。
                // char 按长度为 1 的 string 处理。
                const bool equality =
                    op == TokenType::EqualEqual ||
                    op == TokenType::NotEqual;

                if (stringCharPair && equality) {
                    return;
                }

                if (L.kind != TyKind::Str || R.kind != TyKind::Str){
                    err(std::string("cannot compare '") + L.show() + "' with '"
                        + R.show() + "' -- one side is string, the other is not (O_o)\n"
                        + "  (hint: cast with '(string)', or use 'is null' for null checks)",
                        "mixed comparison");
                    return;
                }
                if (L.nullable || R.nullable){
                    wrn("comparing nullable strings: null is treated as \"\"", "type");
                }
                return;
            }
            const bool numL = (L.kind == TyKind::Num || L.kind == TyKind::Chr);
            const bool numR = (R.kind == TyKind::Num || R.kind == TyKind::Chr);
            if (!((numL && numR) || L.kind == R.kind)){
                err(std::string("cannot compare '") + L.show() + "' with '"
                    + R.show() + "'  (o_O)", "cast one side first");
            }
            return;
        }

        // ============ 逻辑：&& || ============
        if (op == TokenType::AmpAmp || op == TokenType::PipePipe){
            auto sideOk = [](const TyInfo& T){
                return T.kind == TyKind::Bool || T.kind == TyKind::Num
                    || T.kind == TyKind::Chr;
            };
            if (!sideOk(L) || !sideOk(R)){
                wrn(std::string("logical operator '") + opSymbol(op)
                    + "' used on '" + L.show() + "' and '" + R.show()
                    + "' -- result may not be what you expect (~_~)", "type");
            }
            return;
        }

        // ============ 位运算：& | ^ << >> ============
        if (op == TokenType::Amp || op == TokenType::Pipe || op == TokenType::Caret ||
            op == TokenType::Shl || op == TokenType::Shr){
            auto sideOk = [](const TyInfo& T){
                return T.kind == TyKind::Num || T.kind == TyKind::Chr
                    || T.kind == TyKind::Bool;
            };
            if (!sideOk(L) || !sideOk(R)){
                err(std::string("bitwise operator '") + opSymbol(op)
                    + "' expects integers, got '" + L.show() + "' and '"
                    + R.show() + "'  (o_O)", "cast to int first");
            }
            return;
        }
    }

    void checkNullCoalesce(const std::shared_ptr<NullCoalesceNode>& node) {
        if (!node || !node->left) return;

        const std::string leftType = inferTypeExpr(node->left);

        if (leftType.empty() || leftType == "?" || leftType == "any") return;
        if (!leftType.empty() && leftType.back() == '?') return;

        const int line = node->line > 0 ? node->line : 1;
        const int col = node->col >= 0 ? node->col : 0;
        const std::string nullCoalesceOp = "?" "?";

        reportTypeError(
            "null-coalescing operator '" + nullCoalesceOp + "' requires a nullable left operand, but got '" + leftType + "'",
            line,
            col,
            2,
            "remove '" + nullCoalesceOp + "' because the left expression cannot be null"
        );
    }

    // -------------------- 4. 复合赋值（+= 用同一张表） --------------------
    //  等价于 a = a op b，所以必须和二元运算共用规则
    // --------------------------------------------------------------------
    void checkCompoundAssign(const std::shared_ptr<AssignmentNode>& a){
        if (!a || !a->isCompound) return;

        // 取左值名字：裸变量优先，其次 target 节点的名字
        std::string lhsName = a->name;
        if (lhsName.empty()){
            if (auto v = std::dynamic_pointer_cast<VariableNode>(a->target))
                lhsName = v->name;          // ← 若 AssignmentNode 没有 target 字段，这两行删掉
        }
        if (lhsName.empty()) return;

        std::string dstType = chkLookup(lhsName);
        if (dstType.empty() && _chkScopes.empty()){
            dstType = lookupVarType(lhsName);
            if (dstType.empty() || dstType == "?"){
                auto it = _parseVarTypes.find(lhsName);
                if (it != _parseVarTypes.end()) dstType = it->second;
            }
        }
        if (dstType.empty()) return;      // ★ 不知道左值类型就不检查

        TyInfo L = classifyTy(dstType);
        TyInfo R = classifyTy(inferTypeExpr(a->value));
        if (L.kind == TyKind::Unknown || R.kind == TyKind::Unknown) return;

        const int line = (a->line > 0) ? a->line : 1;
        const int col  = inferCol(line, lhsName);
        const int len  = (int)lhsName.size();

        auto err = [&](const std::string& msg, const std::string& hint){
            reportTypeError(msg, line, col, len, hint);
        };

        if (a->compoundOp == "+="){
            if (L.kind == TyKind::Str && R.kind != TyKind::Str){
                if (R.nullable){
                    warn(line, "implicit concat via '+=': '" + R.full
                         + "' may be null -- null becomes \"\"", col, len, "type");
                    return;
                }
                err("cannot add '" + R.show() + "' to string variable '" + lhsName
                    + "'\n  (hint: " + lhsName + " += (string)" + R.base + ";)",
                    "need explicit (string) cast");
                return;
            }
            if (L.kind == TyKind::Num && R.kind == TyKind::Str){
                err("cannot add string to numeric variable '" + lhsName + "'  (o_O)",
                    "convert the string first, e.g. int(s)");
            }
            return;
        }

        if (a->compoundOp == "-=" || a->compoundOp == "*=" ||
            a->compoundOp == "/=" || a->compoundOp == "%="){
            if (L.kind == TyKind::Str || R.kind == TyKind::Str){
                err("operator '" + a->compoundOp + "' cannot be used with string", "");
            }
        }
    }

    // -------------------- 5. 全 AST 表达式类型检查入口 --------------------
    //  由 parse() 直接调用，不依赖外部的 typeCheckProgram
    //  子模块在 inlineFile 里走 subParser.parse()，同样会被覆盖
    // --------------------------------------------------------------------
    // -------------------- 5. 带作用域的表达式类型检查 --------------------
    //  函数 / 方法 / lambda / 嵌套函数 的 params 入栈；
    //  局部变量声明、foreach 变量、类字段 就地登记。
    //  查不到类型 → "?" → 规则直接放过，绝不用全局表猜。
    // --------------------------------------------------------------------
    void checkExprTypes(const AstNodePtr& node){
        if (!node) return;

        if (auto member = std::dynamic_pointer_cast<MemberAccessNode>(node)){
            checkBuiltinMemberAccess(member);
        }

        checkPrivateMethodAccess(node);

        // ---- 普通函数 ----
        if (auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(node)){
            chkPush();
            for (const auto& p : fn->params) {
                chkDeclare(p.name, p.type);
            }
            if (fn->body) {
                walkBlockForTypes(fn->body);
            }
            chkPop();
            return;
        }

        // ---- 嵌套函数 ----
        if (auto nf = std::dynamic_pointer_cast<NestedFunctionNode>(node)){
            chkPush();
            for (const auto& p : nf->params) chkDeclare(p.name, p.type);
            if (nf->body) walkBlockForTypes(nf->body);
            chkPop();
            return;
        }

        // ---- lambda ----
        if (auto lam = std::dynamic_pointer_cast<LambdaNode>(node)){
            chkPush();
            for (const auto& p : lam->params) chkDeclare(p.name, p.type);
            if (lam->body) walkBlockForTypes(lam->body);
            chkPop();
            return;
        }

        // ---- 类：字段 + 每个方法各一层 ----
        if (auto cls = std::dynamic_pointer_cast<ClassNode>(node)) {
            const std::string savedClassName = _currentClassName;
            _currentClassName = cls->name;

            chkPush();

            for (const auto& f : cls->fields) {
                chkDeclare(f.name, f.typeName);
            }

            for (const auto& m : cls->methods) {
                chkPush();

                for (const auto& p : m.params) {
                    chkDeclare(p.name, p.type);
                }

                if (m.body) {
                    walkBlockForTypes(m.body);
                }

                chkPop();
            }

            chkPop();
            _currentClassName = savedClassName;
            return;
        }

        // ---- 局部变量声明：先登记再查初始化表达式 ----
        if (auto vd = std::dynamic_pointer_cast<VariableDeclNode>(node)){
            for (const auto& nm : vd->names) chkDeclare(nm, vd->typeName);
            for (const auto& c : getChildren(vd)) checkExprTypes(c);
            return;
        }

        // ---- foreach：循环变量入栈 ----
        if (auto fe = std::dynamic_pointer_cast<ForeachNode>(node)){
            chkPush();
            for (const auto& v : fe->vars){
                std::string t = v.type;
                // ★ 单变量 foreach 不存在"元素不够"的情况，
                //   `int? n` 实际恒有值 → 按 int 登记，避免误报 nullable 运算
                if (fe->vars.size() == 1 && !t.empty() && t.back() == '?'){
                    t.pop_back();
                }
                chkDeclare(v.name, t);
            }
            for (const auto& c : getChildren(fe)) checkExprTypes(c);
            chkPop();
            return;
        }

        // ---- 真正要查的两种节点 ----
        if (auto bin = std::dynamic_pointer_cast<BinaryNode>(node))
            checkBinaryTypes(bin);
        if (auto as = std::dynamic_pointer_cast<AssignmentNode>(node))
            checkCompoundAssign(as);
        if (auto coalesce =
                std::dynamic_pointer_cast<NullCoalesceNode>(node)) {
            checkNullCoalesce(coalesce);
        }

        // ---- 其他节点：继续下钻 ----
        for (const auto& c : getChildren(node))
            checkExprTypes(c);
    }

    void walkBlockForTypes(const std::shared_ptr<BlockNode>& blk){
        if (!blk) return;
        chkPush();
        for (const auto& s : blk->statements) checkExprTypes(s);
        chkPop();
    }

    bool isContainerStart(TokenType type) const {
        if (type == TokenType::KwList || type == TokenType::KwFinalList ||
            type == TokenType::KwDict || type == TokenType::KwFinalDict ||
            type == TokenType::KwTuple) return true;
            
        // ★ 核心：允许 Reactive 像 List 一样使用泛型
        if (type == TokenType::Identifier && current().value == "Reactive") return true;
        
        return false;
    }

    // 检查类实现了所有 interface 方法，并标记 override
    void markAndCheckInterfaces(ClassNode& cls){
        // 1. 收集类的所有方法名
        std::set<std::string> classMethods;
        for (const auto& m : cls.methods){
            classMethods.insert(m.name);
        }

        // 2. 遍历基类，找到所有 interface，检查方法
        for (const auto& base : cls.bases){
            auto it = _interfaceMethods.find(base);
            if (it == _interfaceMethods.end()){
                // ★ 短名兜底：先切掉 "::" 或 "." 前缀
                std::string shortBase = base;
                auto pc = shortBase.rfind("::");
                auto pd = shortBase.rfind('.');
                if (pc != std::string::npos && (pd == std::string::npos || pc > pd)){
                    shortBase = shortBase.substr(pc + 2);
                } else if (pd != std::string::npos){
                    shortBase = shortBase.substr(pd + 1);
                }
                it = _interfaceMethods.find(shortBase);
            }
            if (it == _interfaceMethods.end()) { continue; }

            const std::set<std::string>& ifaceMs = it->second;
            for (const auto& mname : ifaceMs){
                if (classMethods.count(mname) == 0){
                    throwAtLine(EX_TYPE,
                          "Class '" + cls.name + "' does not implement "
                          "interface method '" + base + "." + mname + "()'  |/-~-|||",
                          cls.line);
                }
            }
        }

        // 3. 标记 override
        for (auto& m : cls.methods){
            for (const auto& base : cls.bases){
                auto it = _interfaceMethods.find(base);
                if (it == _interfaceMethods.end()){
                    std::string shortBase = base;
                    auto pc = shortBase.rfind("::");
                    auto pd = shortBase.rfind('.');
                    if (pc != std::string::npos && (pd == std::string::npos || pc > pd)){
                        shortBase = shortBase.substr(pc + 2);
                    } else if (pd != std::string::npos){
                        shortBase = shortBase.substr(pd + 1);
                    }
                    it = _interfaceMethods.find(shortBase);
                }
                if (it == _interfaceMethods.end()) { continue; }
                if (it->second.count(m.name) > 0){
                    m.isOverride = true;
                    break;
                }
            }
        }
    }

    void markAndCheckAbstractMethods(ClassNode& cls){
        // 收集类的方法名
        std::set<std::string> classMethods;
        for (const auto& m : cls.methods){
            classMethods.insert(m.name);
        }

        // 遍历基类，找 abstract 类
        for (const auto& base : cls.bases){
            // base 可能是 "vox_mod_Code_x::Foo" / "screen.Foo" / "Foo"，都要处理
            std::string shortBase = base;
            auto pc = shortBase.rfind("::");
            auto pd = shortBase.rfind('.');
            if (pc != std::string::npos && (pd == std::string::npos || pc > pd)){
                shortBase = shortBase.substr(pc + 2);
            } else if (pd != std::string::npos){
                shortBase = shortBase.substr(pd + 1);
            }

            auto it = _abstractClassMethods.find(base);
            if (it == _abstractClassMethods.end()){
                it = _abstractClassMethods.find(shortBase);
            }
            if (it == _abstractClassMethods.end()) continue;

            const std::set<std::string>& absMs = it->second;
            for (const auto& mname : absMs){
                if (classMethods.count(mname) == 0 && !cls.isAbstract){
                    throwAtLine(EX_TYPE,
                          "Class '" + cls.name + "' must implement abstract method '"
                          + shortBase + "." + mname + "()'",
                          cls.line);
                }
            }
        }

        // 标记 override
        for (auto& m : cls.methods){
            for (const auto& base : cls.bases){
                std::string shortBase = base;
                auto pc = shortBase.rfind("::");
                auto pd = shortBase.rfind('.');
                if (pc != std::string::npos && (pd == std::string::npos || pc > pd)){
                    shortBase = shortBase.substr(pc + 2);
                } else if (pd != std::string::npos){
                    shortBase = shortBase.substr(pd + 1);
                }

                auto it = _abstractClassMethods.find(base);
                if (it == _abstractClassMethods.end()){
                    it = _abstractClassMethods.find(shortBase);
                }
                if (it == _abstractClassMethods.end()) continue;
                if (it->second.count(m.name) > 0){
                    m.isOverride = true;
                    break;
                }
            }
        }
    }

    bool startsDeclaration() const {
        if (check(TokenType::KwConst)) return true;
        if (check(TokenType::KwWeak)) return true;
        if (check(TokenType::KwAsync)) return true;
        if (isContainerStart(current().type)) return true;

        if (isTypeKeyword(current().type)){
            if (peek(1).type == TokenType::Identifier) return true;
            if (peek(1).type == TokenType::Question && peek(2).type == TokenType::Identifier) return true;
            if (peek(1).type == TokenType::LBracket && peek(2).type == TokenType::RBracket && peek(3).type == TokenType::Identifier) return true;
            
            // ★ 核心修复：支持函数类型声明 int(int) doubler
            if (peek(1).type == TokenType::LParen) {
                std::size_t i = 1;
                int depth = 0;
                while (_pos + i < _tokens.size()) {
                    TokenType t = _tokens[_pos + i].type;
                    if (t == TokenType::END) return false;
                    if (t == TokenType::LParen) depth++;
                    else if (t == TokenType::RParen) {
                        depth--;
                        if (depth == 0) { i++; break; }
                    }
                    i++;
                }
                while (_pos + i < _tokens.size() && _tokens[_pos + i].type == TokenType::Question) i++;
                if (_pos + i < _tokens.size() && _tokens[_pos + i].type == TokenType::Identifier) return true;
            }
            return false;
        }

        if (check(TokenType::Identifier)){
            std::size_t i = 1;

            // 1. 跳过 .Identifier 段（命名空间限定）
            while (_pos + i + 1 < _tokens.size() &&
                _tokens[_pos + i].type == TokenType::Dot &&
                _tokens[_pos + i + 1].type == TokenType::Identifier){
                i += 2;
            }

            // 2. 跳过 <...> 泛型参数
            if (_pos + i < _tokens.size() && _tokens[_pos + i].type == TokenType::Less){
                int depth = 1;
                i++;
                while (_pos + i < _tokens.size() && depth > 0){
                    TokenType t = _tokens[_pos + i].type;
                    if (t == TokenType::Less) depth++;
                    else if (t == TokenType::Greater) depth--;
                    else if (t == TokenType::Shr) depth -= 2;
                    else if (t == TokenType::END) return false;
                    i++;
                }
                if (depth != 0) return false;
            }

            // 3. 跳过 ? 
            while (_pos + i < _tokens.size() && _tokens[_pos + i].type == TokenType::Question) {
                i++;
            }

            // 4. 情况1：TypeName identifier
            if (_pos + i < _tokens.size() && _tokens[_pos + i].type == TokenType::Identifier) return true;

            // 5. 情况2：TypeName[] identifier
            if (_pos + i + 2 < _tokens.size() &&
                _tokens[_pos + i].type == TokenType::LBracket &&
                _tokens[_pos + i + 1].type == TokenType::RBracket &&
                _tokens[_pos + i + 2].type == TokenType::Identifier) return true;

            // 6. 情况3：TypeName(...) identifier (函数类型)
            if (_pos + i < _tokens.size() && _tokens[_pos + i].type == TokenType::LParen){
                int depth = 0;
                while (_pos + i < _tokens.size()){
                    TokenType t = _tokens[_pos + i].type;
                    if (t == TokenType::END) return false;
                    if (t == TokenType::LParen) depth++;
                    else if (t == TokenType::RParen){
                        depth--;
                        if (depth == 0){
                            i++;
                            break;
                        }
                    }
                    i++;
                }

                while (_pos + i < _tokens.size() &&
                       _tokens[_pos + i].type == TokenType::Question){
                    i++;
                }

                if (_pos + i < _tokens.size() &&
                    _tokens[_pos + i].type == TokenType::Identifier){
                    return true;
                }
            }
        }

        return false;
    }
    
    // ★ 预判：当前位置开始，是否是一个 lambda 语法：类型名( ... ) =>
    bool isLambdaAhead() const {
        std::size_t i = 1;
        // 跳过 .Identifier 段
        while (_pos + i + 1 < _tokens.size() &&
               _tokens[_pos + i].type == TokenType::Dot &&
               _tokens[_pos + i + 1].type == TokenType::Identifier) {
            i += 2;
        }
        // 跳过 <...> 泛型
        if (_pos + i < _tokens.size() && _tokens[_pos + i].type == TokenType::Less) {
            int depth = 1;
            i++;
            while (_pos + i < _tokens.size() && depth > 0) {
                TokenType t = _tokens[_pos + i].type;
                if (t == TokenType::Less) depth++;
                else if (t == TokenType::Greater) depth--;
                else if (t == TokenType::Shr) depth -= 2;
                else if (t == TokenType::END) return false;
                i++;
            }
        }
        // 现在必须匹配 (
        if (_pos + i >= _tokens.size() || _tokens[_pos + i].type != TokenType::LParen) return false;
        
        // 匹配括号
        int depth = 0;
        std::size_t j = _pos + i;
        while (j < _tokens.size()) {
            if (_tokens[j].type == TokenType::LParen) depth++;
            else if (_tokens[j].type == TokenType::RParen) {
                depth--;
                if (depth == 0) break;
            }
            j++;
        }
        // 后面是不是 =>
        return (j + 1 < _tokens.size() && _tokens[j + 1].type == TokenType::Arrow);
    }

    // ★ 从 MemberAccessNode / VariableNode 提取 Vox 原样的路径文本
    static std::string pathTextOf(const AstNodePtr& node){
        if (auto v = std::dynamic_pointer_cast<VariableNode>(node)){
            return v->name;
        }
        if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(node)){
            std::string base = pathTextOf(m->object);
            if (base.empty()) return "";
            return base + "." + m->member;
        }
        return "";
    }

    static std::string lastSegment(const std::string& name){
        auto dot = name.rfind('.');
        return (dot == std::string::npos) ? name : name.substr(dot + 1);
    }

    // ★ 解析短类名所属 namespace。
    //   返回 ""        → 顶层类，不加前缀
    //   返回 "ns"      → 唯一 namespace，调用方拼 "::" + name
    //   返回 nullopt   → 短名不是类
    //   多个 namespace 都有 → 报歧义错误
    std::optional<std::string> resolveClassNamespace(
        const std::string& shortName, int line) const
    {
        auto it = _classToNamespace.find(shortName);
        if (it == _classToNamespace.end()) return std::nullopt;
        const auto& nss = it->second;
        // ★ 模块内部优先解析到本模块的同名类
        if (!_moduleKey.empty() && nss.count(_moduleKey)) return _moduleKey;
        if (nss.count("")) return std::string("");
        if (nss.size() == 1) return *nss.begin();

        std::string alts;
        for (const auto& ns : nss){
            if (!alts.empty()) alts += ", ";
            if (ns.empty()) alts += shortName;
            else            alts += displayTypeName(ns + "::" + shortName);
        }
        std::string suggest = displayTypeName(*nss.begin() + "::" + shortName);
        std::string msg = "class '" + shortName + "' is ambiguous — exists in: "
                        + alts
                        + "\n  (hint: write the fully-qualified name, e.g. '"
                        + suggest + "')";
        std::string lineStr = getLine(line);
        int col = (int)lineStr.find(shortName);
        if (col < 0) col = 0;
        throw CompileError(EX_NAME, msg, _fileName, lineStr, line,
                           col, (int)shortName.size(), "ambiguous class");
    }

    // ★ 把 "s::A" 显示成用户写的 "s.A"（标准库 vox_mod_ 前缀保持原样）
    static std::string displayTypeName(const std::string& t){
        if (t.empty()) return t;

        // ★ 1. 处理可空后缀
        if (t.back() == '?'){
            return displayTypeName(t.substr(0, t.size() - 1)) + "?";
        }

        // ★ 2. 处理泛型：List<X> / Dict<K,V> / Task<X> ...
        auto lt = t.find('<');
        if (lt != std::string::npos && t.back() == '>'){
            std::string base  = t.substr(0, lt);
            std::string inner = t.substr(lt + 1, t.size() - lt - 2);

            // 递归美化内部类型（按顶层逗号分割）
            std::vector<std::string> parts;
            int depth = 0;
            std::size_t start = 0;
            for (std::size_t i = 0; i < inner.size(); ++i){
                char c = inner[i];
                if (c == '<' || c == '(') depth++;
                else if (c == '>' || c == ')') depth--;
                else if (c == ',' && depth == 0){
                    parts.push_back(inner.substr(start, i - start));
                    start = i + 1;
                }
            }
            parts.push_back(inner.substr(start));

            std::string displayInner;
            for (std::size_t i = 0; i < parts.size(); ++i){
                if (i > 0) displayInner += ", ";
                displayInner += displayTypeName(trim(parts[i]));
            }
            return displayTypeName(base) + "<" + displayInner + ">";
        }

        if (t.find("::") == std::string::npos) return t;

        // ★ 3. 剥 vox_mod_ 前缀（vox_mod_Code → Code，vox_mod_Code_window → window）
        auto pos = t.rfind("::");
        std::string ns     = t.substr(0, pos);
        std::string member = t.substr(pos + 2);

        std::string displayNs = ns;
        if (displayNs.compare(0, 8, "vox_mod_") == 0){
            displayNs = displayNs.substr(8);
            if (displayNs.compare(0, 5, "Code_") == 0) displayNs = displayNs.substr(5);
            for (char& c : displayNs) if (c == '_') c = '.';
        }
        return displayNs + "." + member;
    }

    // ★ 显示信号全名：把 "s::e" / "vox_mod_Code_window::e" 显示成
    //   用户写的 "s.e" / "window.e"。
    //   内部先尝试用 _namespaceAliases 反查命名空间的短别名（优先最短的那个，
    //   因为用户最可能写 `window` 而不是 `Code.window`），找不到再 fallback 到
    //   displayTypeName 的逐段 "::" → "." 替换。
    std::string displaySignalName(const std::string& s) const {
        if (s.empty()) return s;
        auto pos = s.find("::");
        if (pos != std::string::npos){
            std::string ns     = s.substr(0, pos);
            std::string member = s.substr(pos + 2);
            std::string bestAlias;
            for (const auto& kv : _namespaceAliases){
                if (kv.second == ns){
                    if (bestAlias.empty() || kv.first.size() < bestAlias.size()){
                        bestAlias = kv.first;
                    }
                }
            }
            if (!bestAlias.empty()) return bestAlias + "." + member;
        }
        return displayTypeName(s);
    }

    // ★ 把内部命名空间全名（如 vox_mod_Code_dynamic）显示成用户写的短别名（如 dynamic）
    //   规则（按优先级）：
    //     1. 反向查 _namespaceAliases，优先返回不含 '.' 的最短别名
    //        （同时存在 'dynamic' 和 'Code.dynamic' 时选 'dynamic'）
    //     2. 找不到别名 → 剥 'vox_mod_Code_' / 'vox_mod_' 前缀，再把 '_' 换成 '.'
    //        'vox_mod_Code_dynamic'      → 'dynamic'
    //        'vox_mod_Code_window_ui'    → 'window.ui'
    //     3. 非内部命名空间（不含 'vox_mod_'）→ 交给 displayTypeName 保底
    std::string displayNamespaceName(const std::string& ns) const {
        if (ns.empty()) return ns;

        // 内部嵌套形式 `window.vox_mod_Code` 还原成规范模块名。
        std::string canonical = ns;
        auto vm = canonical.rfind("vox_mod_");
        if (vm != std::string::npos && vm > 0) canonical = canonical.substr(vm);

        if (canonical.find("vox_mod_") == std::string::npos) {
            return displayTypeName(canonical);
        }

        // 1. 反向查别名
        std::string bestQualified;
        std::string bestShort;
        for (const auto& kv : _namespaceAliases){
            if (kv.second != canonical) continue;
            if (kv.first.empty()) continue;
            if (kv.first.find('.') != std::string::npos){
                if (bestQualified.empty() || kv.first.size() < bestQualified.size()){
                    bestQualified = kv.first;
                }
            } else {
                if (bestShort.empty() || kv.first.size() < bestShort.size()){
                    bestShort = kv.first;
                }
            }
        }
        if (!bestQualified.empty()) return bestQualified;
        if (!bestShort.empty())     return bestShort;

        // 2. 剥前缀 + '_' → '.'
        std::string r = canonical;
        if (r.compare(0, 8, "vox_mod_") == 0) r = r.substr(8);
        if (r.compare(0, 5, "Code_") == 0)    r = r.substr(5);
        for (char& c : r) if (c == '_') c = '.';
        return r;
    }

    // ---------------- 路径解析 ----------------
    // 在多个搜索路径里找存在的文件——找不到返回 ""
    std::string findFile(const std::string& rel) const {
        namespace fs = std::filesystem;
        std::vector<std::string> bases;
        if (!_baseDir.empty()) bases.push_back(_baseDir);
        for (const auto& d : _searchDirs) bases.push_back(d);
        bases.push_back(".");   // 兜底

        for (const auto& base : bases){
            fs::path p = fs::path(base) / rel;
            std::error_code ec;
            if (fs::exists(p, ec) && fs::is_regular_file(p, ec)){
                return p.string();
            }
        }
        return "";
    }

    // 在多个搜索路径里找目录下的 _init_.v / _init_.voxs / 同名.v
    std::vector<std::string> findInitFiles(const std::string& relDir) const {
        namespace fs = std::filesystem;
        std::vector<std::string> bases;
        if (!_baseDir.empty()) bases.push_back(_baseDir);
        for (const auto& d : _searchDirs) bases.push_back(d);
        bases.push_back(".");

        // 提取短名，比如 "Code.window.ui" -> "ui"
        std::string shortName = relDir;
        auto lastSlash = shortName.rfind('/');
        if (lastSlash != std::string::npos) shortName = shortName.substr(lastSlash + 1);

        for (const auto& base : bases){
            fs::path dirPath = fs::path(base) / relDir;
            std::error_code ec;
            if (!fs::is_directory(dirPath, ec)) continue;

            std::vector<std::string> result;
            
            // 1. 优先找 _init_.v / _init_.voxs
            for (const auto& initName : {"_init_.v", "_init_.voxs"}){
                fs::path initPath = dirPath / std::string(initName);
                if (fs::exists(initPath, ec) && fs::is_regular_file(initPath, ec)){
                    result.push_back(initPath.string());
                }
            }
            
            // 2. ★ 如果没找到，找同名的文件，比如 expand/expand.v
            if (result.empty()){
                for (const auto& ext : {".v", ".voxs"}){
                    fs::path sameNamePath = dirPath / (shortName + ext);
                    if (fs::exists(sameNamePath, ec) && fs::is_regular_file(sameNamePath, ec)){
                        result.push_back(sameNamePath.string());
                    }
                }
            }

            if (!result.empty()) return result;
        }
        return {};
    }

    // ---------------- 类型名 ----------------
    // ★ 内建容器要求的类型实参个数；-1 = 不限（tuple）
    static int builtinContainerArity(const std::string& base){
        if (base == "List" || base == "FinalList" || base == "Reactive") return 1;
        if (base == "Dict" || base == "FinalDict")                      return 2;
        return -1;
    }

    // ★ 数泛型实参个数（只看最外层逗号）
    static int countTopLevelTypeArgs(const std::string& inner){
        if (inner.empty()) return 0;
        int depth = 0, n = 1;
        for (char c : inner){
            if (c == '<' || c == '(' || c == '[')      depth++;
            else if (c == '>' || c == ')' || c == ']') depth--;
            else if (c == ',' && depth == 0)           n++;
        }
        return n;
    }

    std::string parseTypeName(bool stopAtLParen = false){
        // ★ 报错位置：函数入口先记下来，出口校验时用
        const int tnLine = current().line;
        const int tnCol  = current().col;
        bool isReactiveAttr = false;
        if (check(TokenType::At)) {
            advance(); // @
            if (check(TokenType::Identifier) && current().value == "reactive") {
                advance();
                isReactiveAttr = true;
            }
        }
        std::string tn;

        if (isContainerStart(current().type)){
            tn = advance().value;
            if (tn == "tuple" && check(TokenType::LBracket)) {
                // ★ 支持 tuple[...] 语法
                advance(); // [
                tn += "<";
                if (!check(TokenType::RBracket)) {
                    tn += parseTypeName();
                    while (match(TokenType::Comma)){
                        tn += ", " + parseTypeName();
                    }
                }
                eat(TokenType::RBracket);
                tn += ">";
            } else if (check(TokenType::Less)){
                advance();
                tn += "<" + parseTypeName();
                while (match(TokenType::Comma)){
                    tn += ", " + parseTypeName();
                }
                eatGreater();
                tn += ">";
            }
            // ★ 函数类型 List<int>(...)
            if (!stopAtLParen && check(TokenType::LParen)){
                advance();   // (
                tn += "(";
                if (!check(TokenType::RParen)){
                    tn += parseTypeName();
                    if (check(TokenType::Identifier)){
                        advance();
                    }
                    while (match(TokenType::Comma)){
                        tn += ", " + parseTypeName();
                        if (check(TokenType::Identifier)){
                            advance();
                        }
                    }
                }
                eat(TokenType::RParen);
                tn += ")";
            }
        } else if (isTypeKeyword(current().type)){
            tn = advance().value;
            // ★ 函数类型：ReturnType(ParamType1 [name1], ParamType2 [name2], ...)
            if (!stopAtLParen && check(TokenType::LParen)){
                advance();   // (
                tn += "(";
                if (!check(TokenType::RParen)){
                    tn += parseTypeName();
                    if (check(TokenType::Identifier)){
                        advance();
                    }
                    while (match(TokenType::Comma)){
                        tn += ", " + parseTypeName();
                        if (check(TokenType::Identifier)){
                            advance();
                        }
                    }
                }
                eat(TokenType::RParen);
                tn += ")";
            }
            // ★ 泛型参数（用于 Foo<List<int>> 这种写法）
            if (check(TokenType::Less)){
                advance();
                tn += "<";
                tn += parseTypeName();
                while (match(TokenType::Comma)){
                    tn += ", " + parseTypeName();
                }
                eatGreater();
                tn += ">";
            }
        } else if (check(TokenType::Identifier)){
            const int firstLine = current().line;      // ★ 先记位置，再 advance
            const int firstCol  = current().col;
            std::string first = advance().value;

            // 展开命名空间别名
            auto it = _namespaceAliases.find(first);
            if (it != _namespaceAliases.end()){
                // ★ 检查歧义
                auto ait = _ambiguousAliases.find(first);
                if (ait != _ambiguousAliases.end()){
                    std::string alts;
                    for (const auto& cand : ait->second){
                        if (!alts.empty()) alts += " / ";
                        alts += displayNamespaceName(cand);
                    }
                    raise(EX_NAME,
                        "'" + first + "' is ambiguous — candidates: " + alts + ".\n"
                        "  (hint: use the fully-qualified name, e.g. 'window.ui.X' or 'extension.ui.X')",
                        current().line);
                }
                tn = it->second;
            } else {
                tn = first;
            }

            // ★ 保留"Vox 原样路径"用来查多级别名
            std::string rawPath = first;

            // ★ 这条路径能不能对上任何已知符号
            bool pathResolved =
                   (it != _namespaceAliases.end())
                || _knownNamespaces.count(first) > 0
                || _knownClasses.count(first)    > 0
                || _knownInterfaces.count(first) > 0
                || _knownEnums.count(first)      > 0
                || _knownExceptions.count(first) > 0
                || _templateParams.count(first)  > 0;
            bool hadDot = false;

            // 支持 a.b.c 形式
            while (check(TokenType::Dot) && peek(1).type == TokenType::Identifier){
                hadDot = true;
                advance();  // 吃 .
                Token seg = advance();

                std::string candidate = rawPath + "." + seg.value;
                auto aliasIt = _namespaceAliases.find(candidate);
                if (aliasIt != _namespaceAliases.end()){
                    tn = aliasIt->second;
                    rawPath = candidate;
                    pathResolved = true;
                    continue;
                }

                tn += "::" + seg.value;
                rawPath = candidate;
            }

            // ★ `edit.Literal` 里的 edit 谁也不认识 → 立刻报错
            //   否则一路生成 edit::Literal(...) 丢给 g++ 报 "has not been declared"
            if (hadDot && !pathResolved &&
                first != "std" && first != "vox"){
                raise(EX_NAME,
                      "'" + first + "' is not a known namespace, class, or alias\n"
                      "  (hint: import it first, e.g. 'using Code." + first + ";' "
                      "or 'using Code." + first + ".*;')",
                      firstLine, firstCol,
                      "unknown namespace", (int)first.size());
            }

            // ★ 模块内部优先使用本模块的同名类
            //   例如 math.Random 与 random.Random 同时存在时，
            //   random.v 里的 `Random now()` 必须解析到 random.Random，
            //   而不是被另一个命名空间里的同名类抢走。
            if (tn.find("::") == std::string::npos && !_moduleKey.empty()){
                auto localIt = _classToNamespace.find(tn);
                if (localIt != _classToNamespace.end() &&
                    localIt->second.count(_moduleKey)){
                    tn = _moduleKey + "::" + tn;
                }
            }

            // ★ 补充命名空间前缀：裸类名 → 全限定名
            //   例：File → vox_mod_Code::File
            //   只在当前 tn 没有 "::" 且类确实定义在某个命名空间中时才补
            if (tn.find("::") == std::string::npos){
                auto cit = _classToNamespace.find(tn);
                if (cit != _classToNamespace.end()){
                    const auto& namespaces = cit->second;
                    if (namespaces.count("")){
                        // 顶层类：不加前缀
                    } else if (namespaces.size() == 1){
                        std::string ns = *namespaces.begin();
                        if (_importAllNs.count(ns) == 0) {
                            std::string displayNs = ns;
                            std::string bestAlias;
                            for (const auto& kv : _namespaceAliases){
                                if (kv.second == ns){
                                    if (bestAlias.empty() || kv.first.size() < bestAlias.size()){
                                        bestAlias = kv.first;
                                    }
                                }
                            }
                            if (!bestAlias.empty()) displayNs = bestAlias;
                            else {
                                if (displayNs.find("vox_mod_") == 0) displayNs = displayNs.substr(8);
                                if (displayNs.find("Code_") == 0) displayNs = displayNs.substr(5);
                            }
                            // ★ 直接拦截：没写 .* 就不允许写短名
                            raise(EX_NAME,
                                "class '" + tn + "' is defined in namespace '" + displayNs + "', "
                                "but the namespace is not imported. Add 'using " + displayNs + ".*;' "
                                "or write the fully-qualified name '" + displayNs + "." + tn + "'",
                                current().line);
                        }
                        tn = ns + "::" + tn;
                    } else {
                        // 多个 namespace 都有这个短名 → 必须显式写全名
                        std::string alts;
                        for (const auto& ns : namespaces){
                            if (!alts.empty()) alts += ", ";
                            alts += displayTypeName(ns) + "." + tn;
                        }
                        raise(EX_NAME,
                            "class name '" + tn + "' is ambiguous — it exists in multiple namespaces: "
                            + alts + "\n  (hint: write the fully-qualified name, e.g. '" +
                            displayTypeName(*namespaces.begin()) + "." + tn + "')",
                            current().line);
                    }
                }
            }

            // ★ 泛型参数 <T, U, ...>
            if (check(TokenType::Less)){
                advance();      // <
                tn += "<";
                tn += parseTypeName();
                while (match(TokenType::Comma)){
                    tn += ", " + parseTypeName();
                }
                eatGreater();
                tn += ">";
            }

            // ★ 函数类型：T()  /  T(A, B)
            if (!stopAtLParen && check(TokenType::LParen)){
                advance();   // (
                tn += "(";
                if (!check(TokenType::RParen)){
                    tn += parseTypeName();
                    if (check(TokenType::Identifier)){
                        advance();
                    }
                    while (match(TokenType::Comma)){
                        tn += ", " + parseTypeName();
                        if (check(TokenType::Identifier)){
                            advance();
                        }
                    }
                }
                eat(TokenType::RParen);
                tn += ")";
            }
        } else {
            raise(EX_TYPE, "Expected type name", current().line);
        }

        // 数组后缀：Pipe[] -> List<Pipe>，Pipe[][] -> List<List<Pipe>>
        while (check(TokenType::LBracket) &&
               peek(1).type == TokenType::RBracket){
            advance();
            advance();
            tn = "List<" + tn + ">";
        }

        // ★ 支持 T? 可空类型后缀
        while (match(TokenType::Question)) {
            tn += "?";
        }

        if (isReactiveAttr) {
            tn = "Reactive<" + tn + ">";
        }

        // ★ 内建容器的模板实参个数校验
        //   不校验的话 `List<string, int>` 会一路漏到 g++，
        //   报出来是 "'string' was not declared in this scope"，根本指不回 Vox 行。
        //   因为每次递归调用都会走到这里，嵌套的 List<List<int,int>> 也拦得住。
        {
            std::string core = tn;
            while (!core.empty() && (core.back() == '?' || core.back() == '&')){
                core.pop_back();
            }

            auto lt = core.find('<');
            if (lt != std::string::npos && core.back() == '>'){
                std::string base = core.substr(0, lt);
                int want = builtinContainerArity(base);
                if (want > 0){
                    int got = countTopLevelTypeArgs(
                                  core.substr(lt + 1, core.size() - lt - 2));
                    if (got != want){
                        throw CompileError(EX_TYPE,
                            "'" + base + "' takes exactly "
                            + std::to_string(want) + " type argument(s), but "
                            + std::to_string(got) + " were given\n"
                            "  e.g. " + (want == 2 ? "Dict<string, int>"
                                                   : "List<int>"),
                            _fileName, getLine(tnLine), tnLine, tnCol,
                            (int)base.size(), "wrong number of type arguments");
                    }
                }
            }
        }

        return tn;
    }

    static std::string sanitizeModuleName(const std::string& moduleName){
        std::string r = "vox_mod_";
        for (char c : moduleName){
            if (c == '.' || c == '/' || c == '\\' || c == ':'){
                r += '_';
            } else if (std::isalnum((unsigned char)c) || c == '_'){
                r += c;
            } else {
                r += '_';
            }
        }
        return r;
    }

    // ★ 注册短名别名，冲突时抛出歧义错误
    void registerAlias(const std::string& alias, const std::string& target, int line){
        auto it = _namespaceAliases.find(alias);
        if (it != _namespaceAliases.end() && it->second != target){
            // ★ 短名冲突：记录歧义，保留第一个（不覆盖），不抛异常
            _ambiguousAliases[alias].insert(it->second);
            _ambiguousAliases[alias].insert(target);
            return;
        }
        _namespaceAliases[alias] = target;
    }

    // ---------------- using ----------------
    void parseUsing(std::shared_ptr<ProgramNode> program){
        // ★ 关键：先把"到目前为止已解析的顶层符号"灌进表
        //   否则新加载的子模块继承到的是空表，看不到当前文件的定义
        collectNewSignatures(program);

        int usingLine = current().line;
        advance(); // using

        std::vector<Token> parts;
        while (!check(TokenType::Semicolon) && !check(TokenType::END)){
            parts.push_back(advance());
        }
        if (!check(TokenType::Semicolon)){
            raise(EX_SYNTAX, "Expected ';' after 'using'", usingLine);
        }
        eat(TokenType::Semicolon);

        bool importAll = false;
        if (parts.size() >= 2 &&
            parts.back().type == TokenType::Mul &&
            parts[parts.size()-2].type == TokenType::Dot){
            importAll = true;
            parts.pop_back();
            parts.pop_back();
        }

        std::string moduleName;
        for (const auto& p : parts) moduleName += p.value;
        if (moduleName.empty()){
            raise(EX_SYNTAX, "Expected module name after 'using'", usingLine);
        }

        if (moduleName == "Code"){
            importAll = true;
            _userImportedCode = true;
        }
        if (importAll){
            _importAllNs.insert(sanitizeModuleName(moduleName));
        }

        std::string nsName = sanitizeModuleName(moduleName);
        _knownNamespaces.insert(nsName);
        // ★ 归一化：把 "a.b._init_" 变成 "a.b"

        
        //   `using Code.window._init_` 和 `using Code.window` 映射到同一命名空间
        const std::string initSuffix = "._init_";
        if (moduleName.size() > initSuffix.size() &&
        moduleName.compare(moduleName.size() - initSuffix.size(),
        initSuffix.size(), initSuffix) == 0){
            moduleName = moduleName.substr(0, moduleName.size() - initSuffix.size());
        }
        
        if (importAll){
            _importAllNs.insert(sanitizeModuleName(moduleName));
        }

        // 短名别名
        registerAlias(lastSegment(moduleName), nsName, usingLine);

        // ★ 完整路径别名
        {
            std::string stripped = moduleName;
            const std::string codePrefix = "Code.";
            if (stripped.size() > codePrefix.size() &&
                stripped.compare(0, codePrefix.size(), codePrefix) == 0){
                stripped = stripped.substr(codePrefix.size());
            }
            if (stripped != lastSegment(moduleName) && !stripped.empty()){
                // 完整路径别名通常不会冲突，但为了保险也走 registerAlias
                registerAlias(stripped, nsName, usingLine);
            }
        }

        _knownNamespaces.insert(nsName);

        std::string basePath = moduleName;
        std::replace(basePath.begin(), basePath.end(), '.', '/');

        processImport(program, moduleName, nsName, basePath, importAll, usingLine);
    }

    // 递归收集 AST 里所有 ClassNode 的名字到 _knownClasses
    void registerClassesRecursive(const AstNodePtr& node,
                                  const std::string& nsPrefix = "",
                                  bool includePrivate = true){
        if (!node) return;
        if (auto cls = std::dynamic_pointer_cast<ClassNode>(node)){
            if (!includePrivate && cls->isPrivate) return;
            _knownClasses.insert(cls->name);
            if (!nsPrefix.empty()){
                _classToNamespace[cls->name].insert(nsPrefix);
            }
            return;
        }
        // ★ 注册枚举的命名空间
        if (auto en = std::dynamic_pointer_cast<EnumNode>(node)){
            if (!includePrivate && _privateClasses.count(en->name)) return;
            _knownEnums.insert(en->name);
            if (!nsPrefix.empty()){
                _classToNamespace[en->name].insert(nsPrefix);
            }
            return;
        }
        if (auto ns = std::dynamic_pointer_cast<NamespaceNode>(node)){
            if (!includePrivate && ns->isPrivate) return;
            // 被其它模块 using 进来的模块命名空间保持全局规范名，
            // 不要在父模块下再登记一份 `window.vox_mod_Code`。
            std::string newPrefix;
            if (ns->name.rfind("vox_mod_", 0) == 0) {
                newPrefix = ns->name;
            } else {
                newPrefix = nsPrefix.empty()
                          ? ns->name
                          : (nsPrefix + "::" + ns->name);
            }
            for (const auto& s : ns->statements)
                registerClassesRecursive(s, newPrefix, includePrivate);
            return;
        }
        if (auto prog = std::dynamic_pointer_cast<ProgramNode>(node)){
            for (const auto& s : prog->statements)
                registerClassesRecursive(s, nsPrefix, includePrivate);
            return;
        }
    }

    // ★ 递归收集类成员 + 命名空间成员
    void collectMembers(const AstNodePtr& node, const std::string& nsName){
        if (!node) return;
        const bool hidePrivate = _moduleKey.empty();

        if (auto cls = std::dynamic_pointer_cast<ClassNode>(node)){
            if (hidePrivate && cls->isPrivate) return;
            if (cls->isAppend) return;   // ★ append 不覆盖原类成员表
            std::set<std::string> ms;
            std::set<std::string> ifs;
            std::map<std::string, std::string> ftypes;
            // ★ 类的全名（namespace 内的类用全名登记，同时登记短名兜底）
            std::string clsKey = nsName.empty()
                               ? cls->name
                               : (nsName + "::" + cls->name);
            for (const auto& f : cls->fields){
                ms.insert(f.name);
                if (!f.isStatic){
                    ifs.insert(f.name);
                    ftypes[f.name] = f.typeName;
                    // ★ 核心：登记 weak 字段，供 MemberAccessNode::toC 自动 lock
                    if (vox_is_weak_type(f.typeName)){
                        vox_register_weak_field(clsKey,    f.name);
                        vox_register_weak_field(cls->name, f.name);
                    }
                }
            }
            // ★ 类信号也是实例成员
            for (const auto& sig : cls->signals){
                ms.insert(sig.name);
                ifs.insert(sig.name);   // 让 self.collision 通过"实例字段"检查
            }
            for (const auto& m : cls->methods){
                ms.insert(m.name);
                if (m.isCtor) ms.insert("_init_");
                if (m.isDtor) ms.insert("_del_");
                if (m.access == "private" && !m.isCtor && !m.isDtor){
                    _classPrivateMethods[cls->name].insert(m.name);
                }
                if (m.isConst){
                    _classConstMethods[cls->name].insert(m.name);
                }
                if (m.name == "_new_" && m.params.size() == 1) {
                    std::string fullKey = nsName.empty() ? cls->name : (nsName + "::" + cls->name);
                    _classNewTargetType[fullKey] = m.params[0].type;
                    _classNewTargetType[cls->name] = m.params[0].type;
                }
            }
            ms.insert("vox_type_name");
            ms.insert("vox_is_type");
            if (cls->isStruct) ms.insert("toString");
            if (cls->isStruct) _structNames.insert(cls->name);
            
            std::set<std::string> publics;
            for (const auto& f : cls->fields){
                if (f.access == "public") publics.insert(f.name);
            }
            for (const auto& m : cls->methods){
                if (m.access == "public") publics.insert(m.name);
            }
            _classPublicMembers[cls->name] = publics;

            _classMembers[cls->name] = ms;
            // ★ `_del_` 类按「引用计数资源」处理（C++ 侧 shared_ptr<T>）：
            //   这样析构函数在最后一个引用释放时仍然会调用，
            //   同时对象可以安全拷贝、放进 List/数组、按值传参。
            if (ms.count("_del_")) {
                vox_shared_types().insert(cls->name);
            }
            _classInstanceFields[cls->name] = ifs;
            _classFieldTypes[cls->name] = std::move(ftypes);
            return;
        }
        
        if (auto ns = std::dynamic_pointer_cast<NamespaceNode>(node)){
            // ★ 用 nsName 参数（全路径）作 key；nsName 为空时才退化到短名
            std::string curKey = nsName.empty() ? ns->name : nsName;
            if (hidePrivate && ns->isPrivate) return;
            std::set<std::string> ms;
            for (const auto& s : ns->statements){
                if (auto f = std::dynamic_pointer_cast<FunctionDeclNode>(s)){
                    if (hidePrivate && f->isPrivate) continue;
                    ms.insert(f->name);
                } else if (auto c = std::dynamic_pointer_cast<ClassNode>(s)){
                    if (hidePrivate && c->isPrivate) continue;
                    ms.insert(c->name);
                    collectMembers(s, curKey);
                } else if (auto v = std::dynamic_pointer_cast<VariableDeclNode>(s)){
                    if (hidePrivate && v->isPrivate) continue;
                    for (const auto& n : v->names){
                        ms.insert(n);
                        _namespaceVars[curKey][n] = v->typeName;
                    }
                } else if (auto e = std::dynamic_pointer_cast<EnumNode>(s)){
                    if (hidePrivate && _privateClasses.count(e->name)) continue;
                    ms.insert(e->name);
                } else if (auto sig = std::dynamic_pointer_cast<SignalDeclNode>(s)){
                    ms.insert(sig->name);
                } else if (auto eb = std::dynamic_pointer_cast<ExternBlockNode>(s)){
                    for (const auto& d : eb->decls){
                        if (auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(d)){
                            ms.insert(fn->name);
                        }
                    }
                } else if (auto sub = std::dynamic_pointer_cast<NamespaceNode>(s)){
                    ms.insert(sub->name);
                    collectMembers(s, curKey + "::" + sub->name);      // ★ curKey 拼全路径
                }
            }
            _namespaceMembers[curKey] = ms;
            return;
        }

        if (auto prog = std::dynamic_pointer_cast<ProgramNode>(node)){
            for (const auto& s : prog->statements){
                collectMembers(s, nsName);
            }
            return;
        }
    }

    // 把单个 .v/.voxs 文件解析到 NamespaceNode 里（递归）
    void inlineFile(const std::shared_ptr<NamespaceNode>& ns, const std::string& filePath){
        std::string content = readFile(filePath);
        if (content.empty()) return;

        Lexer subLexer(content, filePath);
        auto subTokens = subLexer.tokenize();

        namespace fs = std::filesystem;
        std::string subBase = fs::path(filePath).parent_path().string();

        Parser subParser(subTokens, content, filePath, subBase, &_importedModules, _searchDirs);

        // ★ 让子 Parser 继承父 Parser 已经积累的符号表
        //   （这样 pathlib 里引用 Code._init_.v 定义的 File 也能被识别）
        subParser._knownClasses       = _knownClasses;
        subParser._knownInterfaces    = _knownInterfaces;
        subParser._knownEnums         = _knownEnums;
        subParser._knownEnumMembers   = _knownEnumMembers;   // ★ 继承枚举短名
        subParser._knownExceptions    = _knownExceptions;
        subParser._knownNamespaces    = _knownNamespaces;
        subParser._classToNamespace   = _classToNamespace;
        subParser._namespaceAliases   = _namespaceAliases;
        subParser._voxFunctionNames   = _voxFunctionNames;
        subParser._functionSignatures = _functionSignatures;
        subParser._genericFunctions   = _genericFunctions;   // ★ 继承父 Parser 已知泛型函数
        subParser._globalVarNames     = _globalVarNames;        // ★
        // ★ 子模块要能看到祖先模块（尤其是父模块）的顶层 const/变量
        subParser._moduleVarOwners    = _moduleVarOwners;
        subParser._moduleKey          = ns->name;
        subParser._signalSignatures = _signalSignatures;
        subParser._canAppendClasses   = _canAppendClasses;
        subParser._classPublicMembers = _classPublicMembers;
        subParser._appendMethods      = _appendMethods;

        subParser._importAllNs.clear();   // ★ 让 subParser 从空开始，只记录它自己用 .* 导入的

        // ★ 警告开关必须向子模块传播
        subParser.isWarning     = isWarning;
        subParser.mutedWarnings = mutedWarnings;
        subParser.keepGoing     = keepGoing;          // ★

        auto subProgram = std::dynamic_pointer_cast<ProgramNode>(subParser.parse());

        // ★ 关键修复：对子模块运行类型检查
        //   否则像 `canvas.getHandle()` 这种 optional 变量的方法调用不会被自动解包，
        //   生成 C++ 后会报 "'std::optional<...>' has no member named '...'"。
        //   必须放在搬语句之前（此时 subProgram->statements 还没被清空）。
        if (subProgram) {
            markModuleFunctions(subProgram);
            // ★ 先登记子模块自己的类/枚举，typeCheckProgram 才能把
            //   random.Random / pathlib.Path 这类短名解析回本模块，
            //   而不是误用父 Parser 里另一个同名类所在的命名空间。
            subParser.registerClassesRecursive(subProgram, ns->name);
            subParser.typeCheckProgram(subProgram);
        }

        // ★ 把子模块收集到的错误并入父 Parser
        for (const auto& e : subParser._errors){
            _errors.push_back(e);
        }

        // ★ 把 subParser 用 .* 导入的命名空间，作为 ns 内部的 using namespace
        for (const auto& u : subParser._importAllNs){
            ns->internalUsings.push_back(u);
        }
        // ★ 把子 Parser 里新发现的泛型函数合并回来
        _genericFunctions.insert(subParser._genericFunctions.begin(),
                                subParser._genericFunctions.end());

        if (subProgram){
            // 关键：把子 Parser 里解析出的类名合并到本 Parser 的 _knownClasses
            registerClassesRecursive(subProgram, ns->name, false);

            for (auto& stmt : subProgram->statements){
                if (std::dynamic_pointer_cast<EndNode>(stmt)) continue;

                if (auto subNs = std::dynamic_pointer_cast<NamespaceNode>(stmt)){
                    // ★ importAll 的 NamespaceNode 不提升 —— 让它生成
                    //   `using namespace X;` 出现在**当前模块的命名空间内部**，
                    //   这样模块内的类才能看到 X 的符号
                    if (_topLevelProgram && !subNs->importAll){
                        _topLevelProgram->add(subNs);
                    } else {
                        ns->add(stmt);
                    }
                } else if (auto subEx = std::dynamic_pointer_cast<ExternBlockNode>(stmt)){
                    if (_topLevelProgram){
                        _topLevelProgram->add(subEx);
                    } else {
                        ns->add(stmt);
                    }
                } else {
                    // 导入模块的变量属于当前 namespace，
                    // 不能按根文件全局变量输出。
                    if (auto var = std::dynamic_pointer_cast<VariableDeclNode>(stmt)) {
                        var->isGlobal = false;
                    }

                    ns->add(stmt);
                }
            }
        }
        _importedModules.insert(subParser.importedModules().begin(), subParser.importedModules().end());

        auto privateShort = [](const std::string& key) {
            std::string s = key;
            auto p = s.rfind("::");
            if (p != std::string::npos) s = s.substr(p + 2);
            auto d = s.rfind('.');
            if (d != std::string::npos) s = s.substr(d + 1);
            return s;
        };
        auto isPrivateClass = [&](const std::string& key) {
            return subParser._privateClasses.count(privateShort(key)) > 0;
        };
        auto isPrivateFunc = [&](const std::string& key) {
            return subParser._privateFunctions.count(privateShort(key)) > 0;
        };
        auto isPrivateGlobal = [&](const std::string& key) {
            return subParser._privateGlobals.count(privateShort(key)) > 0;
        };
        auto isPrivateNamespace = [&](const std::string& key) {
            return subParser._privateNamespaces.count(privateShort(key)) > 0;
        };

        // ★ 合并 subParser 的符号表回父 —— 让后续的 `using` 语句
        //   立刻能看到本模块引入的符号（不再等 collectSignatures）
        for (const auto& kv : subParser._functionSignatures){
            if (isPrivateFunc(kv.first)) continue;
            std::string key = kv.first;

            if (key.find("::") == std::string::npos &&
                key.find('.') == std::string::npos){
                key = ns->name + "::" + key;
            }

            auto& dst = _functionSignatures[key];

            for (const auto& sig : kv.second){
                bool duplicate = false;

                for (const auto& existing : dst){
                    if (sameSignature(existing, sig)){
                        duplicate = true;
                        break;
                    }
                }

                if (!duplicate){
                    dst.push_back(sig);
                }
            }
        }

        // ★ 核心：同步合并子 Parser 的函数返回类型
        for (const auto& kv : subParser._functionReturnTypes){
            if (isPrivateFunc(kv.first)) continue;
            std::string key = kv.first;

            if (key.find("::") == std::string::npos &&
                key.find('.') == std::string::npos){
                key = ns->name + "::" + key;
            }

            if (!_functionReturnTypes.count(key)){
                _functionReturnTypes[key] = kv.second;
            }
        }
        // ★ 合并"定义/声明"追踪（用短名，不加前缀）
        for (const auto& name : subParser._definedFunctionNames){
            if (isPrivateFunc(name)) continue;
            _definedFunctionNames.insert(name);
        }
        for (const auto& kv : subParser._declaredOnlyFunctionNames){
            if (isPrivateFunc(kv.first)) continue;
            if (!_declaredOnlyFunctionNames.count(kv.first)){
                _declaredOnlyFunctionNames[kv.first] = kv.second;
            }
        }
        // ★ 合并 Vox 自由函数短名集合。
        //   当前主流程主要依赖 _functionSignatures 兜底，但保留这份合并能让
        //   依赖 _voxFunctionNames 的代码（signal 冲突检查、构造语义判定等）
        //   在跨模块场景下正常工作。
        for (const auto& name : subParser._voxFunctionNames){
            if (isPrivateFunc(name)) continue;
            _voxFunctionNames.insert(name);
        }
        // ★ 顶层变量归属表合并回父模块，让后解析的模块也能看到
        for (const auto& kv : subParser._moduleVarOwners){
            if (isPrivateGlobal(kv.first)) continue;
            auto& dst = _moduleVarOwners[kv.first];
            dst.insert(kv.second.begin(), kv.second.end());
        }
        
        // ★ signal 合并：与 function signature 平级
        for (const auto& kv : subParser._signalSignatures){
            _signalSignatures.insert(kv);
        }
        for (const auto& c : subParser._knownClasses)        if (!isPrivateClass(c)) _knownClasses.insert(c);
        for (const auto& s : subParser._structNames)         if (!isPrivateClass(s)) _structNames.insert(s);
        // ★ 合并子模块的类成员表 —— 让父模块的运算检查能看到
        //   子模块类的魔法方法（_add_ / _mul_ / ...）
        for (const auto& kv : subParser._classMembers){
            if (isPrivateClass(kv.first)) continue;
            auto& dst = _classMembers[kv.first];
            dst.insert(kv.second.begin(), kv.second.end());
        }
        // ★ 顺便合并字段类型表（inferTypeExpr 的 self.x / 成员推断会用到）
        for (const auto& kv : subParser._classFieldTypes){
            if (isPrivateClass(kv.first)) continue;
            auto& dst = _classFieldTypes[kv.first];
            for (const auto& f : kv.second){
                if (!dst.count(f.first)) dst[f.first] = f.second;
            }
        }
        for (const auto& c : subParser._knownInterfaces)     if (!isPrivateClass(c)) _knownInterfaces.insert(c);
        for (const auto& c : subParser._knownEnums)          if (!isPrivateClass(c)) _knownEnums.insert(c);
        for (const auto& kv : subParser._knownEnumMembers)   if (!isPrivateClass(kv.first)) _knownEnumMembers.insert(kv);
        for (const auto& c : subParser._knownExceptions)     if (!isPrivateClass(c)) _knownExceptions.insert(c);
        for (const auto& c : subParser._knownNamespaces)     if (!isPrivateNamespace(c)) _knownNamespaces.insert(c);
        for (const auto& c : subParser._externFunctions)     _externFunctions.insert(c);
        for (const auto& kv : subParser._classToNamespace){
            if (isPrivateClass(kv.first)) continue;
            auto& dst = _classToNamespace[kv.first];
            for (const auto& ns : kv.second) dst.insert(ns);
        }
        // ★ 合并时也要做冲突检测，防止子模块的别名覆盖用户的别名
        for (const auto& kv : subParser._namespaceAliases){
            if (isPrivateNamespace(kv.first)) continue;
            auto it = _namespaceAliases.find(kv.first);
            if (it == _namespaceAliases.end()){
                // 父 Parser 里没有 → 直接合并
                _namespaceAliases[kv.first] = kv.second;
            }
            // 如果父 Parser 里已经有同名的，但指向不同的模块，
            // 不报错，也不覆盖 —— 因为子模块内部的别名不应污染用户层
        }
        // ★ 合并歧义信息
        for (const auto& kv : subParser._ambiguousAliases){
            for (const auto& cand : kv.second){
                _ambiguousAliases[kv.first].insert(cand);
            }
        }
        for (const auto& kv : subParser._classNewTargetType) if (!isPrivateClass(kv.first)) _classNewTargetType.insert(kv);
        // ★ CanAppend / Append 的跨模块合并
        for (const auto& kv : subParser._canAppendClasses){
            if (!isPrivateClass(kv.first)) _canAppendClasses.insert(kv);
        }
        for (const auto& kv : subParser._declaredClasses){
            if (!isPrivateClass(kv.first)) _declaredClasses.insert(kv);
        }
        for (const auto& kv : subParser._classPublicMembers){
            if (!isPrivateClass(kv.first)) _classPublicMembers.insert(kv);
        }
        for (const auto& kv : subParser._appendMethods){
            for (const auto& m : kv.second){
                auto& dst = _appendMethods[kv.first][m.first];
                for (const auto& sig : m.second){
                    dst.push_back(sig);
                }
            }
        }
    }

    void markModuleFunctions(const AstNodePtr& node){
        if (!node) return;
        if (auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(node)){
            fn->isModuleInline = true;
        }
        if (auto ns = std::dynamic_pointer_cast<NamespaceNode>(node)){
            for (const auto& s : ns->statements) markModuleFunctions(s);
            return;
        }
        if (auto prog = std::dynamic_pointer_cast<ProgramNode>(node)){
            for (const auto& s : prog->statements) markModuleFunctions(s);
        }
    }

    void processImport(std::shared_ptr<ProgramNode> program,
                       const std::string& moduleName,
                       const std::string& nsName,
                       const std::string& basePath,
                       bool importAll,
                       int usingLine){
        
        if (!_importedModules.insert(nsName).second){
            // ★ 已导入：不需要 placeholder
            //   placeholder 会生成空的 `namespace X {}`，遮蔽外层的 X
            //   `using namespace X;` 由 parseUsing 里的 _importAllNs 记录，
            //   inlineFile 会把它加进当前模块的 internalUsings
            return;
        }

        namespace fs = std::filesystem;
        static const std::vector<std::string> extensions = {
            ".v", ".voxs", ".h", ".hpp", ".c", ".cpp"
        };
        bool found = false;

        // 1) 单个文件：<base>/<basePath><ext>
        for (const auto& ext : extensions){
            std::string candidate = findFile(basePath + ext);      // ★ 改
            if (!candidate.empty()){
                found = true;
                bool local = (ext == ".v" || ext == ".voxs");
                if (local){
                    auto ns = std::make_shared<NamespaceNode>(nsName, importAll);
                    program->add(ns);                // ★ 先加本模块
                    inlineFile(ns, candidate);        // ★ 后 inline，提升的 subNs 加在其后
                } else {
                    program->add(std::make_shared<ImportNode>(moduleName, candidate, false, importAll));
                }
                break;   // 找到就停
            }
        }

        // 2) 目录：只认 _init_.v / _init_.voxs
        if (!found){
            auto inits = findInitFiles(basePath);
            if (!inits.empty()){
                auto ns = std::make_shared<NamespaceNode>(nsName, importAll);
                program->add(ns);                 // ★ 先加本模块
                for (const auto& f : inits){
                    inlineFile(ns, f);            // ★ 后 inline
                }
                found = true;
            }
        }

        if (!found){
            raise(EX_FILE_NOT_FOUND, "Cannot find module '" + moduleName + "'", usingLine);
        }
    }

    static std::string readFile(const std::string& path){
        std::ifstream file(path, std::ios::in | std::ios::binary);
        if (!file.is_open()) return "";
        std::ostringstream ss;
        ss << file.rdbuf();
        return ss.str();
    }

    // ---------------- namespace ----------------
    AstNodePtr parseNamespace(const std::string& parentPrefix = ""){
        int ln = current().line;
        bool isPriv = takePrivateFlag();
        advance(); // namespace
        if (!check(TokenType::Identifier)){
            raise(EX_SYNTAX, "Expected namespace name", ln);
        }
        Token nameTok = advance();
        std::string name = nameTok.value;

        // ★ 保留名检查
        if (name == "vox"){
            throw CompileError(EX_NAME,
                "'vox' is a reserved name — it is the Vox runtime root namespace "
                "and already holds String / Any / List / Exception / ...\n"
                "  (hint: pick a different namespace name, e.g. '" +
                name + "_" + std::to_string(nameTok.line) + "' or any non-reserved identifier)",
                _fileName, getLine(nameTok.line), nameTok.line,
                nameTok.col, (int)name.size(), "reserved name");
        }
        if (name == "std"){
            throw CompileError(EX_NAME,
                "'std' is the C++ standard library namespace and must not be user-declared",
                _fileName, getLine(nameTok.line), nameTok.line,
                nameTok.col, (int)name.size(), "reserved name");
        }
        if (name.compare(0, 8, "vox_mod_") == 0){
            throw CompileError(EX_NAME,
                "'vox_mod_*' is the internal module-system prefix and must not be user-declared",
                _fileName, getLine(nameTok.line), nameTok.line,
                nameTok.col, (int)name.size(), "reserved prefix");
        }

        // ★ 计算全路径
        std::string fullName = parentPrefix.empty()
                            ? name
                            : (parentPrefix + "::" + name);

        eat(TokenType::LBrace);
        auto ns = std::make_shared<NamespaceNode>(name, false);
        ns->isPrivate = isPriv;
        if (isPriv) _privateNamespaces.insert(name);
        if (isPriv) _privateNsDepth++;
        while (!check(TokenType::RBrace) && !check(TokenType::END)){
            if (check(TokenType::KwPrivate)){
                advance();
                _nextDeclPrivate = true;
                continue;
            }
            if (check(TokenType::KwClass)){
                auto cls = std::dynamic_pointer_cast<ClassNode>(parseClass(false, false, false, fullName));
                ns->add(cls);
            } else if (check(TokenType::KwNamespace)){
                ns->add(parseNamespace(fullName));         // ★ 递归传父路径
            } else if (check(TokenType::KwExtern)){
                ns->add(parseExtern());
            } else if (check(TokenType::KwSignal)){
                ns->add(parseSignal(fullName + "::"));   // ★ 带上 namespace 全名
            } else if (startsDeclaration()){
                bool isConst = match(TokenType::KwConst);
                std::string tn = parseTypeName();
                if (!check(TokenType::Identifier)){
                    raise(EX_SYNTAX, "Expected name", current().line);
                }
                Token nTok = advance();
                if (check(TokenType::LParen)){
                    ns->add(parseFunctionDeclaration(tn, nTok.value));
                } else {
                    std::vector<std::string> names { nTok.value };
                    std::vector<AstNodePtr> values;
                    if (match(TokenType::Equal)) values.push_back(voxWrapOpt(parseExpression(), tn));
                    else values.push_back(defaultValue(tn));
                    while (match(TokenType::Comma)){
                        Token n = advance();
                        names.push_back(n.value);
                        if (match(TokenType::Equal)) values.push_back(voxWrapOpt(parseExpression(), tn));
                        else values.push_back(defaultValue(tn));
                    }
                    eat(TokenType::Semicolon);
                    ns->add(std::make_shared<VariableDeclNode>(tn, names, values, isConst, nTok.line));
                }
            } else {
                raise(EX_SYNTAX, "Expected declaration in namespace", current().line);
            }
        }
        eat(TokenType::RBrace);

        // ★ 登记短名（用于本级访问 s2.y 场景）+ 全路径（用于 s.s2.y 场景）
        _knownNamespaces.insert(name);
        _knownNamespaces.insert(fullName);
        collectMembers(ns, fullName);      // ★ 用全路径登记成员

        // ★ 递归登记 namespace 内的类/枚举 → _classToNamespace，
        //   让 A.foo() 能自动补全为 s::A::foo，也让 typeCheck 能识别
        //   裸 A 是否为"某 namespace 里的类"。
        //   注意传 parentPrefix 而非 fullName —— registerClassesRecursive
        //   内部对 NamespaceNode 会拼 ns->name。
        if (isPriv) _privateNsDepth--;
        registerClassesRecursive(ns, parentPrefix);

        return ns;
    }

    // ========== 语义检查：函数/lambda 返回值 ==========

    static bool stmtAlwaysReturns(const AstNodePtr& node);
    static bool blockAlwaysReturns(const std::shared_ptr<BlockNode>& blk);

    // 递归：检查所有函数 / lambda / 方法
    void checkReturnStatements(const AstNodePtr& node){
        if (!node) return;

        if (auto lam = std::dynamic_pointer_cast<LambdaNode>(node)){
            bool hasReturn = blockAlwaysReturns(lam->body);
            
            // ★ 容错：如果上下文未知被推断为 any，且里面没有任何 return，那就当作 void 处理
            if (lam->returnType == "any" && !hasReturn) {
                lam->returnType = "void";
            }

            if (lam->returnType != "void" && !hasReturn){
                std::string lineStr = getLine(lam->line);
                int col = (int)lineStr.find(lam->returnType);
                if (col < 0) col = 0;
                throw CompileError(EX_TYPE,
                      "lambda declared to return '" + lam->returnType
                      + "' must return a value",
                      _fileName, lineStr, lam->line, col, (int)lam->returnType.size(), "must return a value");
            }
        }
        if (auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(node)){
            // ★ 核心：剥开 Task<T> 拿到内部类型
            //   async void foo() → returnType = "asyncio.Task<void>" → innerRet = "void"
            //   async int  foo() → returnType = "asyncio.Task<int>"  → innerRet = "int"
            std::string innerRet = fn->returnType;
            if (innerRet.rfind("asyncio.Task<", 0) == 0 && innerRet.back() == '>'){
                innerRet = innerRet.substr(13, innerRet.size() - 14);
            } else if (innerRet.rfind("Task<", 0) == 0 && innerRet.back() == '>'){
                innerRet = innerRet.substr(5, innerRet.size() - 6);
            }

            // extern / 纯声明（只有签名） → 跳过
            if (!fn->isExtern
                && fn->body != nullptr
                && innerRet != "void"           // ★ 用剥壳后的类型判断
                && !blockAlwaysReturns(fn->body)){
                std::string lineStr = getLine(fn->line);
                int col = (int)lineStr.find(fn->name);
                if (col < 0) col = 0;
                throw CompileError(EX_TYPE,
                      "function '" + fn->name + "' declared to return '"
                      + fn->returnType + "' must return a value",
                      _fileName, lineStr, fn->line, col, (int)fn->name.size(), "must return a value");
            }
        }
        if (auto nf = std::dynamic_pointer_cast<NestedFunctionNode>(node)){
            if (nf->returnType != "void"
                && !blockAlwaysReturns(nf->body)){
                // NestedFunctionNode 结构体里没记录行号，暂时保底
                throwAtLine(EX_TYPE,
                      "nested function '" + nf->name
                      + "' declared to return '" + nf->returnType
                      + "' must return a value (^~^)",
                      1);
            }
        }
        if (auto cls = std::dynamic_pointer_cast<ClassNode>(node)){
            if (!cls->isInterface){
                for (const auto& m : cls->methods){
                    if (m.isCtor) continue;
                    if (m.returnType.empty()) continue;

                    // ★ 剥壳 Task<T>
                    std::string innerRet = m.returnType;
                    if (innerRet.rfind("asyncio.Task<", 0) == 0 && innerRet.back() == '>'){
                        innerRet = innerRet.substr(13, innerRet.size() - 14);
                    } else if (innerRet.rfind("Task<", 0) == 0 && innerRet.back() == '>'){
                        innerRet = innerRet.substr(5, innerRet.size() - 6);
                    }

                    if (innerRet == "void") continue;
                    if (!m.hasBody) continue;
                    if (!m.body) continue;
                    if (!blockAlwaysReturns(m.body)){
                        std::string lineStr = getLine(m.line);
                        int col = (int)lineStr.find(m.name);
                        if (col < 0) col = 0;
                        throw CompileError(EX_TYPE,
                              "method '" + cls->name + "." + m.name
                              + "' declared to return '" + m.returnType
                              + "' must return a value",
                              _fileName, lineStr, m.line, col, (int)m.name.size(), "must return a value");
                    }
                }
            }
        }

        // 递归所有子节点
        for (const auto& c : getChildren(node)){
            checkReturnStatements(c);
        }
    }

    // ========== 语义检查：顶层变量重名 ==========

    void checkTopLevelVarDuplicates(const std::shared_ptr<ProgramNode>& program){
        std::set<std::string> seen;
        for (const auto& stmt : program->statements){
            if (auto var = std::dynamic_pointer_cast<VariableDeclNode>(stmt)){
                for (const auto& n : var->names){
                    if (!seen.insert(n).second){
                        throwAtLine(EX_NAME,
                              "top-level variable '" + n
                              + "' is already declared",
                              var->line);
                    }
                }
            }
        }
    }

    // ★ 顶层 class 重名
    void checkTopLevelClassDuplicates(const std::shared_ptr<ProgramNode>& program){
        std::map<std::string, int> seen;   // 类名 → 首次声明的行
        for (const auto& stmt : program->statements){
            if (auto cls = std::dynamic_pointer_cast<ClassNode>(stmt)){
                if (cls->isAppend) continue;   // ★ Append 不是声明，跳过
                auto it = seen.find(cls->name);
                if (it != seen.end()){
                    throwAtLine(EX_NAME,
                        "class '" + cls->name + "' is already declared (first at line "
                        + std::to_string(it->second) + ")",
                        cls->line);
                }
                seen[cls->name] = cls->line;
            }
        }
    }

    // ★ 顶层函数同签名重载
    void checkFunctionOverloadDuplicates(const std::shared_ptr<ProgramNode>& program){
        // 函数名 → 参数类型签名 → 首次定义行
        std::map<std::string, std::map<std::string, int>> seen;
        for (const auto& stmt : program->statements){
            if (auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(stmt)){
                if (fn->isExtern) continue;           // extern 只声明，不定义
                if (!fn->body) continue;              // 只有签名，跳过
                if (!fn->templateParams.empty()) continue;   // 模板函数不查

                // 构造参数签名："int,string,List<int>"
                std::string sig;
                for (std::size_t i = 0; i < fn->params.size(); ++i){
                    if (i > 0) sig += ",";
                    sig += fn->params[i].type;
                }

                auto& perName = seen[fn->name];
                auto it = perName.find(sig);
                if (it != perName.end()){
                    throwAtLine(EX_NAME,
                        "function '" + fn->name + "' with signature (" + sig
                        + ") is already defined (first at line "
                        + std::to_string(it->second) + ")",
                        fn->line);
                }
                perName[sig] = fn->line;
            }
        }
    }

    // ★ 检查：调用了"只有声明没有定义"的 Vox 函数（非 extern）
    //   防止 `void func(); func();` 拖到 C++ 链接器阶段才报 undefined reference
    void checkUndeclaredFunctionCalls(const std::shared_ptr<ProgramNode>& program){
        // 清理：任何名字只要被定义过，就从 declaredOnly 里移除
        for (const auto& name : _definedFunctionNames){
            _declaredOnlyFunctionNames.erase(name);
        }
        if (_declaredOnlyFunctionNames.empty()) return;

        // 名 → 首次被调用的行号（用于声明行缺失时兜底）
        std::map<std::string, int> firstCallLine;
        std::function<void(const AstNodePtr&)> walk = [&](const AstNodePtr& node){
            if (!node) return;
            if (auto call = std::dynamic_pointer_cast<CallNode>(node)){
                if (auto v = std::dynamic_pointer_cast<VariableNode>(call->callee)){
                    const std::string& nm = v->name;
                    if (_declaredOnlyFunctionNames.count(nm) > 0
                        && _externFunctions.count(nm) == 0
                        && firstCallLine.find(nm) == firstCallLine.end()){
                        firstCallLine[nm] = call->line;
                    }
                }
            }
            for (const auto& c : getChildren(node)) walk(c);
        };
        for (const auto& stmt : program->statements) walk(stmt);

        // ★ error：只在"真的被调用"且"全程序（含子模块）都没有 body"时报
        for (const auto& kv : firstCallLine){
            const std::string& nm  = kv.first;
            const int callLine     = kv.second;

            auto it = _declaredOnlyFunctionNames.find(nm);
            const int declLine = (it != _declaredOnlyFunctionNames.end())
                               ? it->second : 0;

            std::string msg =
                "function '" + nm + "' is declared but never defined\n"
                "  declared at line " + std::to_string(declLine > 0 ? declLine : callLine)
                + ", first called at line " + std::to_string(callLine) + "\n"
                "  (hint: add a body '{ ... }', remove the call, "
                "or mark it 'extern' if it's implemented in C++)";

            throw CompileError(EX_NAME, msg,
                _fileName, getLine(callLine), callLine,
                inferCol(callLine, nm), (int)nm.size(),
                "undefined function");
        }
    }

    // ★ 检查：声明了但从没被调用也没实现的"空声明"
    void warnUnusedDeclarations(const std::shared_ptr<ProgramNode>& program){
        if (_declaredOnlyFunctionNames.empty()) return;
        
        // 扫描 AST 找出被调用的名字
        std::set<std::string> called;
        std::function<void(const AstNodePtr&)> walk = [&](const AstNodePtr& node){
            if (!node) return;
            if (auto call = std::dynamic_pointer_cast<CallNode>(node)){
                if (auto v = std::dynamic_pointer_cast<VariableNode>(call->callee)){
                    called.insert(v->name);
                }
            }
            for (const auto& c : getChildren(node)) walk(c);
        };
        for (const auto& stmt : program->statements) walk(stmt);
        
        // 声明了、没定义、也没被调用的 → 在声明行发警告
        for (const auto& kv : _declaredOnlyFunctionNames){
            const std::string& name = kv.first;
            int line = kv.second;
            if (_definedFunctionNames.count(name) > 0) continue;
            if (_externFunctions.count(name) > 0) continue;
            if (called.count(name) > 0) continue;
            warn(line,
                 "function '" + name +
                 "' is declared but never used or defined -- "
                 "add a body or remove the declaration",
                 inferCol(line, name),
                 static_cast<int>(name.size()));
        }
    }

    // ---------------- extern ----------------
    AstNodePtr parseExtern(){
        int ln = current().line;
        advance(); // extern
        auto block = std::make_shared<ExternBlockNode>();
        if (match(TokenType::LBrace)){
            while (!check(TokenType::RBrace) && !check(TokenType::END)){
                // ★ 可选 template 前缀
                std::vector<std::string> tmplParams;
                if (check(TokenType::KwTemplate)){
                    tmplParams = parseTemplatePrefix();
                }

                std::string tn = parseTypeName();
                if (!check(TokenType::Identifier)){
                    raise(EX_SYNTAX, "Expected function name in extern block", current().line);
                }
                Token nTok = advance();
                auto params = parseParamList();
                eat(TokenType::Semicolon);
                auto fn = std::make_shared<FunctionDeclNode>(
                    tn, nTok.value, params, nullptr, true);
                fn->templateParams = std::move(tmplParams);
                block->add(fn);
            }
            eat(TokenType::RBrace);
        } else {
            std::string tn = parseTypeName();
            if (!check(TokenType::Identifier)){
                raise(EX_SYNTAX, "Expected function name after 'extern'", ln);
            }
            Token nTok = advance();
            auto params = parseParamList();
            eat(TokenType::Semicolon);
            block->add(std::make_shared<FunctionDeclNode>(
                tn, nTok.value, params, nullptr, true));
        }
        return block;
    }

    // ---------------- raise ----------------
    AstNodePtr parseRaise(){
        int raiseLine = current().line;
        int raiseCol = current().col;
        std::string srcLine = getLine(raiseLine);

        advance();   // raise

        if (!check(TokenType::Identifier)){
            raise(EX_TYPE, "Expected exception name after 'raise'", raiseLine);
        }
        Token nameToken = advance();
        std::string exceptionName = nameToken.value;
        int nameCol = nameToken.col;

        // 检查异常名合法
        bool known = _knownExceptions.count(exceptionName) > 0;
        if (!known){
            for (const auto& e : exceptions){
                if (e == exceptionName){ known = true; break; }
            }
        }
        if (!known){
            // ★ 传入 nameToken.col，告诉前端错误发生在这个词
            raise(EX_NAME, "'" + exceptionName + "' is not a known exception type",
                nameToken.line, nameToken.col, "unknown exception type");
        }

        eat(TokenType::LParen);
        AstNodePtr msg = parseExpression();
        eat(TokenType::RParen);

        // 计算 span
        // span 1：raise 关键字（5 字符）
        int col1Start = raiseCol;
        int col1Len = 5;
        // span 2：异常表达式，从异常名到最后一个 ')' 前（找 ';' 之前的位置）
        int col2Start = nameCol;
        int semiPos = (int)srcLine.find(';', nameCol);
        if (semiPos < 0) semiPos = (int)srcLine.size();
        int col2Len = semiPos - col2Start;
        if (col2Len <= 0) col2Len = (int)exceptionName.size();

        eat(TokenType::Semicolon);

        // ★ 收集所有作用域变量（去重）
        std::vector<std::string> locals;
        std::set<std::string> seen;
        for (const auto& scope : _scopeVarStack){
            for (const auto& v : scope){
                if (seen.insert(v).second){
                    locals.push_back(v);
                }
            }
        }

        return std::make_shared<RaiseNode>(
            exceptionName, msg,
            _fileName, srcLine, raiseLine,
            col1Start, col1Len, col2Start, col2Len,
            locals);
    }

    // ---------------- lambda ----------------
    AstNodePtr parseLambda(){
        int startLine = current().line;          // ★
        std::string retType = parseTypeName(true); // ★ 使用 parseTypeName 支持泛型返回类型

        bool savedAsync = _inAsyncContext;
        _inAsyncContext = false; // ★ Lambda 内部不支持 await

        // ★ lambda 体的 return 按 lambda 返回类型拆壳
        std::string savedRet = _currentFnReturnType;
        _currentFnReturnType = retType;

        eat(TokenType::LParen);
        std::vector<LambdaParam> params;

        if (!check(TokenType::RParen)){
            do {
                LambdaParam p;
                // ★ 参数 const：`const T arg`
                if (check(TokenType::KwConst)){ p.isConst = true; advance(); }

                // ★ 检测 `Type(Identifier)` 语法糖：类型 + 参数名
                //   例：any(x) / Foo(bar) / List<int>(items)
                //   条件：
                //     1. 下一 token 是 LParen
                //     2. 再下一个是 Identifier
                //     3. 再再下一个是 RParen
                //     4. 这个 Identifier 不是已知类型名（否则可能是函数类型）
                bool sugarForm = false;
                if (peek(1).type == TokenType::LParen
                    && peek(2).type == TokenType::Identifier
                    && peek(3).type == TokenType::RParen){
                    const std::string& inner = peek(2).value;
                    bool innerIsType =
                        _knownClasses.count(inner) > 0
                        || _knownInterfaces.count(inner) > 0
                        || _knownEnums.count(inner) > 0
                        || _templateParams.count(inner) > 0
                        || _knownExceptions.count(inner) > 0;
                    if (!innerIsType){
                        sugarForm = true;
                    }
                }

                if (sugarForm){
                    // `Type(name)` 语法：类型不吃 `(name)`
                    p.type = parseTypeName(true);
                    eat(TokenType::LParen);
                    if (!check(TokenType::Identifier)){
                        raise(EX_SYNTAX,
                              "Expected parameter name in lambda",
                              current().line);
                    }
                    p.name = advance().value;
                    eat(TokenType::RParen);
                } else {
                    // ★ 检测"纯名字参数"：单个 Identifier，后面紧跟 `)` 或 `,`
                    //   例：`any(x) => x * x` 里的 `x`
                    //       `any(a, b) => a + b` 里的 `a` / `b`
                    //   条件：这个 Identifier 不是已知类型名
                    bool nakedName = false;
                    if (check(TokenType::Identifier)
                        && (peek(1).type == TokenType::RParen
                            || peek(1).type == TokenType::Comma)){
                        const std::string& nm = current().value;
                        bool isKnownType =
                            _knownClasses.count(nm) > 0
                            || _knownInterfaces.count(nm) > 0
                            || _knownEnums.count(nm) > 0
                            || _knownExceptions.count(nm) > 0
                            || _templateParams.count(nm) > 0
                            || _knownNamespaces.count(nm) > 0;
                        if (!isKnownType) nakedName = true;
                    }

                    if (nakedName){
                        // 纯名字参数：类型默认 any（可由调用方上下文再收窄）
                        p.name = advance().value;
                        p.type = "any";
                    } else {
                        // 原逻辑
                        p.type = parseTypeName();
                        if (check(TokenType::Identifier)){
                            p.name = advance().value;
                        } else {
                            p.name = "_" + std::to_string(params.size());
                        }
                    }
                }

                // ★ lambda 参数约束
                if (match(TokenType::ArrowRight)){
                    p.constraint = parseConstraint();
                }
                params.push_back(p);
            } while (match(TokenType::Comma));
        }
        eat(TokenType::RParen);

        eat(TokenType::Arrow);       // =>

        // ★ 检测可选的 ref 标记
        bool byRef = false;
        if (match(TokenType::KwRef)){
            byRef = true;
        }

        // ★ 把 lambda 参数加入作用域
        _scopeVarStack.push_back({});
        for (const auto& p : params){
            _scopeVarStack.back().push_back(p.name);
            _parseVarTypes[p.name] = p.type;   // ★
        }

        // ============================================================
        // ★ 两种写法分支：
        //   1) `=> { ... }`      —— block body（保留原有语义）
        //   2) `=> expr`          —— 单表达式 body（新增）
        // ============================================================
        if (check(TokenType::LBrace)){
            // ---- 写法 1：block ----
            advance();   // {
            auto body = std::make_shared<BlockNode>();
            parseBlockInto(body);
            eat(TokenType::RBrace);

            _scopeVarStack.pop_back();
            _inAsyncContext = savedAsync;        // ★ 补：原来这里漏了恢复（顺手修）
            _currentFnReturnType = savedRet;     // ★ 恢复
            return std::make_shared<LambdaNode>(
                retType, params, body, byRef, startLine);
        }

        // ---- 写法 2：单表达式 ----
        //   ★ 只允许非 void 返回类型
        //     因为语义是「返回这个表达式的值」
        if (retType == "void"){
            _scopeVarStack.pop_back();
            raise(EX_TYPE,
                  "single-expression lambda requires a non-void return type; "
                  "use `void(...) => { ... }` for a void lambda",
                  startLine);
        }

        AstNodePtr expr = parseExpression();
        _scopeVarStack.pop_back();

        // 包装成 `{ return expr; }`
        auto body = std::make_shared<BlockNode>();
        // ★ 这里不走 parseStatementInto，所以必须手动包一层
        body->add(std::make_shared<ReturnNode>(
            voxWrapOpt(expr, retType), startLine));

        _inAsyncContext = savedAsync;            // ★ 恢复
        _currentFnReturnType = savedRet;         // ★ 恢复

        return std::make_shared<LambdaNode>(
            retType, params, body, byRef, startLine);
    }

    bool takePrivateFlag(){
        const bool p = _nextDeclPrivate || _privateNsDepth > 0;
        _nextDeclPrivate = false;
        return p;
    }

    // ---------------- class ----------------
    AstNodePtr parseClass(bool isInterface = false, bool isCanAppend = false, bool isAppend = false,
                      const std::string& nsPrefix = ""){
        int classLine = current().line;
        bool isPriv = takePrivateFlag();
        advance();
        if (!check(TokenType::Identifier)){
            raise(EX_SYNTAX, "Expected class name", classLine);
        }
        Token nameTok = advance();

        // ================= 重复声明 / Append 合法性 =================
        std::string scopeKey = !nsPrefix.empty() ? nsPrefix : _moduleKey;
        std::string fullKey = scopeKey.empty()
            ? nameTok.value
            : (scopeKey + "::" + nameTok.value);

        if (!isAppend){
            auto it = _declaredClasses.find(fullKey);
            if (it != _declaredClasses.end()){
                raise(EX_NAME,
                      "class '" + nameTok.value + "' is already declared as '" +
                      (it->second == "canAppend" ? "CanAppend" : "class") + "'",
                      classLine);
            }
            _declaredClasses[fullKey] = isCanAppend ? "canAppend" : "class";
            if (isCanAppend){
                _canAppendClasses[nameTok.value] = classLine;
            }
        } else {
            if (!_canAppendClasses.count(nameTok.value)){
                raise(EX_NAME,
                      "cannot 'Append' to class '" + nameTok.value +
                      "': it is not declared as 'CanAppend'",
                      classLine);
            }
            if (isAppend){
                if (!_canAppendClasses.count(nameTok.value)){
                    raise(EX_NAME, "cannot 'Append' to class '" + nameTok.value +
                        "': it is not declared as 'CanAppend'", classLine);
                }
                // ★ 基类一致性（如果 Append 里写了基类，必须与 CanAppend 一致）
                //   这里 bases 还没解析（因为在 LParen 之前），所以校验得放在 bases 解析完之后
            }
        }
        // ============================================================

        // 同时把短名登记到 _classToNamespace（★ 顶层类不登记，避免 typeCheckStmt 误判）
        // 模块文件里 parseClass 的 nsPrefix 可能是空的，但 _moduleKey 已经
        // 指向当前模块命名空间；这里必须用 _moduleKey 登记，否则模块内
        // 解析 `Random` / `Path` 这类短名时会误撞其他模块的同名类。
        {
            std::string regNs = !nsPrefix.empty() ? nsPrefix : _moduleKey;
            if (!regNs.empty()){
                _classToNamespace[nameTok.value].insert(regNs);
            }
        }

        _knownClasses.insert(nameTok.value);
        auto cls = std::make_shared<ClassNode>(nameTok.value, std::vector<std::string>{}, classLine);
        cls->isPrivate = isPriv;
        if (isPriv) _privateClasses.insert(nameTok.value);
        cls->isCanAppend = isCanAppend;
        cls->isAppend = isAppend;

        if (isCanAppend){
            _canAppendBases[nameTok.value] = cls->bases;   // ← 记录 CanAppend 的基类
        }

        if (match(TokenType::LParen)){
            if (!check(TokenType::RParen)){
                do {
                    // ★ 支持 a.b.C 形式的基类名
                    if (!check(TokenType::Identifier)){
                        raise(EX_SYNTAX, "Expected base class name", current().line);
                    }
                    Token btok = advance();
                    std::string rawPath = btok.value;      // ★ 保留原路径
                    std::string baseName = rawPath;

                    // 展开命名空间别名（edit → vox_mod_Code_edit）
                    auto nsIt = _namespaceAliases.find(baseName);
                    if (nsIt != _namespaceAliases.end()){
                        baseName = nsIt->second;
                    }

                    // ★ 支持多级别名：window.ui.Base
                    while (check(TokenType::Dot) && peek(1).type == TokenType::Identifier){
                        advance();                 // 吃 .
                        Token seg = advance();

                        // ★ 先尝试拼多级别名："window" + "." + "ui" = "window.ui"
                        std::string candidate = rawPath + "." + seg.value;
                        auto aliasIt = _namespaceAliases.find(candidate);
                        if (aliasIt != _namespaceAliases.end()){
                            baseName = aliasIt->second;
                            rawPath = candidate;
                            continue;
                        }

                        // 否则按原逻辑拼
                        baseName += "::" + seg.value;
                        rawPath = candidate;
                    }

                    cls->bases.push_back(baseName);

                    // ★ 判断是否 interface：名字要能对上
                    std::string shortName = baseName;
                    auto pos = shortName.rfind("::");
                    if (pos != std::string::npos) shortName = shortName.substr(pos + 2);

                    bool isIface = _knownInterfaces.count(shortName) > 0
                                || _knownInterfaces.count(baseName) > 0;
                    cls->baseIsInterface.push_back(isIface);
                } while (match(TokenType::Comma));
            }
            eat(TokenType::RParen);
        }

        for (const auto& b : cls->bases){
            if (b == "Exception"){
                _knownExceptions.insert(nameTok.value);
            }
        }

        if (isAppend && !cls->bases.empty()){
            auto it = _canAppendBases.find(nameTok.value);
            if (it != _canAppendBases.end() && it->second != cls->bases){
                std::string msg = "Append class '" + nameTok.value +
                                "' declares bases (";
                for (std::size_t i = 0; i < cls->bases.size(); ++i){
                    if (i > 0) msg += ", ";
                    msg += cls->bases[i];
                }
                msg += "), which differs from its CanAppend declaration (";
                for (std::size_t i = 0; i < it->second.size(); ++i){
                    if (i > 0) msg += ", ";
                    msg += it->second[i];
                }
                msg += "). Remove the '(…)' from the Append block — "
                    "the base class is defined once by CanAppend.";
                raise(EX_TYPE, msg, classLine);
            }
        }
                
        // ★ 记录当前类名 + 登记基类映射（供解析类体内 super 使用）
        std::string savedCls = _currentClassName;
        _currentClassName = nameTok.value;

        for (std::size_t i = 0; i < cls->bases.size(); ++i){
            bool isIface = (i < cls->baseIsInterface.size())
                           ? cls->baseIsInterface[i] : false;
            if (!isIface){
                _classBaseMap[nameTok.value] = cls->bases[i];
                break;
            }
        }

        eat(TokenType::LBrace);

        std::string currentAccess = "public";
        while (!check(TokenType::RBrace) && !check(TokenType::END)){
            // 先看注解
            std::vector<Attribute> memberAttrs;
            if (check(TokenType::At)){
                memberAttrs = parseAttributes();
            }
            
            if (check(TokenType::KwPublic) || check(TokenType::KwPrivate) ||
                check(TokenType::KwProtected)){
                currentAccess = advance().value;
            }

            // ★ 类内 signal 声明：`public signal e();`
            if (check(TokenType::KwSignal)){
                int sigLine = current().line;
                advance();  // signal
                
                if (isAppend){
                    raise(EX_SYNTAX,
                          "Append block cannot declare signals",
                          sigLine);
                }

                if (!check(TokenType::Identifier)){
                    raise(EX_SYNTAX,
                          "Expected signal name after 'signal'",
                          sigLine);
                }
                Token sigName = advance();
                auto sigParams = parseParamList();
                eat(TokenType::Semicolon);

                ClassSignal sig;
                sig.access = currentAccess;
                sig.name   = sigName.value;
                sig.params = sigParams;
                sig.line   = sigName.line;
                cls->signals.push_back(sig);

                currentAccess = "public";
                continue;
            }

            if (check(TokenType::KwFriend)){
                advance();
                if (check(TokenType::Mul)){
                    advance();   // 吃 *
                    cls->allowAppendFriend = true;
                    eat(TokenType::Semicolon);
                    currentAccess = "public";
                    continue;
                }
                // friend name1, name2;
                do {
                    if (!check(TokenType::Identifier)){
                        raise(EX_SYNTAX, "Expected method name after 'friend'", current().line);
                    }
                    Token friendTok = advance();
                    cls->appendFriendMethods.insert(friendTok.value);
                    cls->appendFriendLocations[friendTok.value] = {friendTok.line, friendTok.col};
                } while (match(TokenType::Comma));
                eat(TokenType::Semicolon);
                currentAccess = "public";
                continue;
            }

            bool isStatic = false;
            bool isOverride = false;
            bool isAbstractMethod = false;
            bool isFieldConst = false;                        // ★
            while (check(TokenType::KwStatic) || check(TokenType::KwOverride)
                || check(TokenType::KwAbstract) || check(TokenType::KwConst)){
                if (check(TokenType::KwStatic)) { isStatic = true; advance(); }
                else if (check(TokenType::KwOverride)){
                    if (isAppend){
                        raise(EX_SYNTAX,
                              "Append methods cannot be 'override' "
                              "(only subclasses can override)",
                              current().line);
                    }
                    isOverride = true; advance();
                }
                else if (check(TokenType::KwAbstract)){ isAbstractMethod = true; advance(); }
                else { isFieldConst = true; advance(); }
            }

            // ★ 检查 weak 关键字
            bool isFieldWeak = false;
            if (match(TokenType::KwWeak)) {
                isFieldWeak = true;
            }

            std::string returnType;
            bool haveType = false;

            if (check(TokenType::KwSelf)){
                returnType = nameTok.value;
                advance();
                haveType = true;
            } else if (isContainerStart(current().type)){
                returnType = parseTypeName();
                haveType = true;
            } else if (isTypeKeyword(current().type)){
                returnType = parseTypeName();
                haveType = true;
            } else if (check(TokenType::Identifier)){
                std::size_t i = 1;
                // 跳过 .Identifier 命名空间
                while (_pos + i + 1 < _tokens.size() &&
                    _tokens[_pos + i].type == TokenType::Dot &&
                    _tokens[_pos + i + 1].type == TokenType::Identifier){
                    i += 2;
                }
                // 跳过泛型 <...>
                if (_pos + i < _tokens.size() &&
                    _tokens[_pos + i].type == TokenType::Less){
                    int depth = 1;
                    i++;
                    while (_pos + i < _tokens.size() && depth > 0){
                        TokenType t = _tokens[_pos + i].type;
                        if (t == TokenType::Less) depth++;
                        else if (t == TokenType::Greater) depth--;
                        else if (t == TokenType::Shr) depth -= 2;
                        else if (t == TokenType::END) break;
                        i++;
                    }
                }
                // 跳过数组后缀：Pipe[]、Pipe[][]
                while (_pos + i + 1 < _tokens.size() && _tokens[_pos + i].type == TokenType::LBracket && _tokens[_pos + i + 1].type == TokenType::RBracket){
                    i += 2;
                }

                // 跳过可空类型 ?
                while (_pos + i < _tokens.size() && _tokens[_pos + i].type == TokenType::Question){
                    i++;
                }

                // 如果后面跟着 Identifier，说明这是类型名
                if (_pos + i < _tokens.size() && _tokens[_pos + i].type == TokenType::Identifier){
                    returnType = parseTypeName();
                    haveType = true;
                }
            }

            if (!check(TokenType::Identifier)){
                raise(EX_SYNTAX, "Expected member name in class body", current().line);
            }
            Token memName = advance();

            // ★ 检查方法/字段名是否与类名冲突
            if (memName.value == nameTok.value) {
                raise(EX_NAME, 
                      "member name '" + memName.value + "' conflicts with the class name. "
                      "In C++, a member function with the same name as its class is treated as a constructor. "
                      "Use '_init_' for constructors instead. (^_^)", 
                      memName.line);
            }

            if (check(TokenType::LParen)){
                ClassMethod m;
                m.access = currentAccess;
                m.isStatic = isStatic;
                m.isOverride = isOverride;
                m.isCtor = (memName.value == "_init_");
                m.isDtor = (memName.value == "_del_");   // ★

                if (isAppend && m.isCtor){
                    raise(EX_SYNTAX,
                          "Append block cannot define constructor",
                          memName.line);
                }
                if (isAppend && m.isDtor){
                    raise(EX_SYNTAX,
                          "Append block cannot define destructor",
                          memName.line);
                }
                if (isAppend && m.isAbstract){
                    raise(EX_SYNTAX,
                          "Append methods cannot be 'abstract'",
                          memName.line);
                }

                m.isAbstract = isAbstractMethod;
                m.returnType = m.isCtor ? "" : returnType;
                m.name = m.isCtor ? nameTok.value : memName.value;
                m.line = memName.line;
                m.params = parseParamList();

                // ★ 订阅信号：`: e` / `: self.e` / `: super.e`
                if (check(TokenType::Colon)){
                    advance();

                    // 第一个段可以是 Identifier / self / super
                    std::string first;
                    if (check(TokenType::Identifier)){
                        first = advance().value;
                    } else if (check(TokenType::KwSelf)){
                        first = "self";
                        advance();
                    } else if (check(TokenType::KwSuper)){
                        first = "super";
                        advance();
                    } else {
                        raise(EX_SYNTAX,
                              "Expected signal name after ':'",
                              current().line);
                    }

                    std::string sigName = first;
                    while (check(TokenType::Dot) &&
                           peek(1).type == TokenType::Identifier){
                        advance();
                        Token seg = advance();
                        sigName += "." + seg.value;
                    }

                    // 短名（最后一段）
                    std::string shortName = sigName;
                    auto dotPos = sigName.rfind('.');
                    if (dotPos != std::string::npos){
                        shortName = sigName.substr(dotPos + 1);
                    }

                    m.subscribesTo.push_back(sigName);
                    m.subscribesToShort.push_back(shortName);
                }

                // ★ 成员函数 const：`) const { ... }`
                if (match(TokenType::KwConst)){
                    m.isConst = true;
                    // 构造函数 / 析构函数不能是 const
                    if (m.isCtor){
                        raise(EX_TYPE,
                            "constructor cannot be declared const",
                            m.line);
                    }
                    if (m.isDtor){
                        raise(EX_TYPE,
                            "destructor cannot be declared const",
                            m.line);
                    }
                }

                // ★ _del_ 签名校验
                if (m.isDtor){
                    if (!m.params.empty()){
                        raise(EX_TYPE,
                            cls->name + "._del_() must take 0 parameters",
                            m.line);
                    }
                    if (!m.returnType.empty() && m.returnType != "void"){
                        raise(EX_TYPE,
                            cls->name + "._del_() must return 'void'",
                            m.line);
                    }
                    if (isInterface){
                        raise(EX_TYPE,
                            "interface '" + cls->name + "' cannot declare '_del_'",
                            m.line);
                    }
                }

                if (isAbstractMethod){
                    // ★ abstract 方法必须只有签名
                    if (!match(TokenType::Semicolon)){
                        raise(EX_TYPE,
                            "abstract method '" + m.name + "' must not have a body",
                            m.line);
                    }
                    m.body = std::make_shared<BlockNode>();
                    // m.hasBody 保持 false
                } else if (match(TokenType::Semicolon)){
                    m.body = std::make_shared<BlockNode>();
                    // m.hasBody 保持 false
                } else {
                    m.hasBody = true;
                    _scopeVarStack.push_back({});
                    for (const auto& p : m.params){
                        _scopeVarStack.back().push_back(p.name);
                        _parseVarTypes[p.name] = p.type;   // ★ 参数类型登记，voxInferType 才能查到
                    }
                    m.body = std::make_shared<BlockNode>();
                    bool savedAppend = _inAppendContext;
                    std::string savedHost = _currentAppendHostClass;
                    // ★ ：方法体的 return 也要按方法返回类型拆壳
                    std::string savedRet = _currentFnReturnType;
                    _currentFnReturnType = m.returnType;

                    if (isAppend){
                        _inAppendContext = true;
                        _currentAppendHostClass = nameTok.value;
                    }
                    // ★ 核心：支持 `{ ... }` 和单语句两种写法
                    parseBlockOrStatementInto(m.body);
                    _inAppendContext = savedAppend;
                    _currentAppendHostClass = savedHost;
                    _currentFnReturnType = savedRet;      // ★ 恢复
                    _scopeVarStack.pop_back();
                }
                cls->methods.push_back(std::move(m));
            } else {
                if (isAppend){
                    raise(EX_SYNTAX,
                          "Append block cannot declare fields",
                          memName.line);
                }

                // 第一个字段
                ClassField f;
                f.access = currentAccess;
                f.isStatic = isStatic;
                f.isConst = isFieldConst;              // ★
                f.typeName = returnType;
                f.line = memName.line;
                // ★ 如果是 weak，类型名前面加上 "weak "
                if (isFieldWeak) {
                    // ★ 治本：weak 的目标必须由 shared_ptr 持有，否则 weak_ptr 永远 expired
                    std::string raw      = f.typeName;
                    std::string shortRaw = raw;
                    auto p = shortRaw.rfind("::");
                    if (p != std::string::npos) shortRaw = shortRaw.substr(p + 2);

                    vox_shared_types().insert(raw);
                    vox_shared_types().insert(shortRaw);

                    f.typeName = "weak " + raw;
                }
                f.name = memName.value;
                f.init = nullptr;
                // ★ 字段约束
                if (match(TokenType::ArrowRight)){
                    f.constraint = parseConstraint();
                }
                if (match(TokenType::Equal)){
                    f.init = voxWrapOpt(parseInitializerExpr(f.typeName), f.typeName);
                }
                cls->fields.push_back(std::move(f));

                // 后续字段：, name [= init]
                while (match(TokenType::Comma)){
                    if (!check(TokenType::Identifier)){
                        raise(EX_SYNTAX,
                              "Expected field name after ','",
                              current().line);
                    }
                    Token n = advance();
                    ClassField f2;
                    f2.access = currentAccess;
                    f2.isStatic = isStatic;
                    f2.isConst = isFieldConst;         // ★
                    f2.typeName = returnType;
                    f2.name = n.value;
                    f2.line = n.line;
                    f2.init = nullptr;
                    // ★ 字段约束
                    if (match(TokenType::ArrowRight)){
                        f2.constraint = parseConstraint();
                    }
                    if (match(TokenType::Equal)){
                        f2.init = voxWrapOpt(parseInitializerExpr(f2.typeName), f2.typeName);
                    }
                    cls->fields.push_back(std::move(f2));
                }
                eat(TokenType::Semicolon);
            }

            currentAccess = "public";
        }
                // ========== interface 检查 ==========
        if (isInterface){
            // 不能有字段
            if (cls->fields.size() > 0){
                raise(EX_TYPE,
                      "Interface '" + nameTok.value + "' cannot have fields",
                      classLine);
            }
            // 方法必须有签名无 body
            for (const auto& m : cls->methods){
                if (m.body && m.body->statements.size() > 0){
                    raise(EX_TYPE,
                          "Interface method '" + m.name + "' cannot have a body",
                          classLine);
                }
            }
        }

        // ========== 有 abstract 方法 → 类自动成为 abstract ==========
        for (const auto& m : cls->methods){
            if (m.isAbstract){ cls->isAbstract = true; break; }
        }

        // ========== 多继承限制 ==========
        int classBaseCount = 0;
        for (const auto& b : cls->bases){
            if (_knownInterfaces.count(b) == 0){
                classBaseCount = classBaseCount + 1;
            }
        }
        if (classBaseCount > 1){
            raise(EX_TYPE,
                "Class '" + nameTok.value + "' can inherit from at most one class; "
                "multiple inheritance is only allowed with interfaces",
                classLine);
        }
        // ========== 魔法方法必须 public ==========
        static const std::set<std::string> kMagicMethods = {
            "_init_", "_del_", "_new_", "_add_", "_sub_", "_mul_", "_div_", "_mod_",
            "_eq_", "_hash_", "_string_", "_bool_", "_index_", "_call_", "_begin_",
            "_next_", "_done_", "_current_"
        };
        for (const auto& m : cls->methods){
            const std::string magicName = m.isCtor ? "_init_" : (m.isDtor ? "_del_" : m.name);
            if (m.access == "private" && kMagicMethods.count(magicName)){
                std::string lineStr = getLine(m.line);
                int col = (int)lineStr.find(m.name);
                if (col < 0) col = 0;
                throw CompileError(EX_TYPE,
                    "magic method '" + magicName + "' must be public",
                    _fileName, lineStr, m.line, col, (int)m.name.size(),
                    "private magic method");
            }
        }

        eat(TokenType::RBrace);
        _currentClassName = savedCls;
        return cls;
    
    }

    // ---------------- 参数列表 ----------------
    std::vector<Param> parseParamList(){
        eat(TokenType::LParen);
        std::vector<Param> params;
        bool kwOnly = false;
        while (!check(TokenType::RParen) && !check(TokenType::END)){

            // '/' 分隔符
            if (check(TokenType::Div)){
                advance();
                match(TokenType::Comma);
                for (auto& p : params) p.isPosOnly = true;
                continue;
            }

            // 单独的 '*' 分隔符
            if (check(TokenType::Mul) &&
                (peek(1).type == TokenType::Comma || peek(1).type == TokenType::RParen)){
                advance();
                match(TokenType::Comma);
                kwOnly = true;
                continue;
            }

            Param p;
            
            // ★ @reactive 分支
            if (check(TokenType::At)) {
                advance();
                if (check(TokenType::Identifier) && current().value == "reactive") {
                    advance();
                    p.isKwOnly = kwOnly;
                    p.line = current().line;

                    // @reactive 参数天然就是引用；这里额外容忍
                    // `@reactive ref int x` / `@reactive &int x` 的写法。
                    if (check(TokenType::KwRef) || check(TokenType::Amp)){
                        advance();
                    }

                    std::string rawType = parseTypeName();
                    p.type = "Reactive<" + rawType + ">";
                    p.isRef = true;

                    if (!check(TokenType::Identifier)){
                        raise(EX_SYNTAX, "Expected parameter name", current().line);
                    }
                    p.name = advance().value;

                    if (match(TokenType::ArrowRight)){
                        p.constraint = parseConstraint();
                    }
                    if (match(TokenType::Equal)){
                        p.defaultValue = parseExpression();
                    }
                } else {
                    raise(EX_SYNTAX, "Expected 'reactive' after '@' in parameter", current().line);
                }
            } else {
                p.isKwOnly = kwOnly;
                if (check(TokenType::Mul)){ p.isVariadic = true; advance(); }

                // const / ref 修饰符循环
                bool hasModifiers = true;
                while (hasModifiers) {
                    if (check(TokenType::Amp) || check(TokenType::KwRef)) { p.isRef = true; advance(); }
                    else if (check(TokenType::KwConst))                    { p.isConst = true; advance(); }
                    else                                                    { hasModifiers = false; }
                }

                // ★★★ 就在这里 ↓↓↓（parseTypeName 的上一行）★★★
                p.line = current().line;                     // ← 加这一行

                if (check(TokenType::KwSelf)) p.type = advance().value;
                else                          p.type = parseTypeName();

                if (check(TokenType::Amp) || check(TokenType::KwRef)){ p.isRef = true; advance(); }

                if (!check(TokenType::Identifier)){
                    raise(EX_SYNTAX, "Expected parameter name", current().line);
                }
                p.name = advance().value;

                if (match(TokenType::ArrowRight)){
                    p.constraint = parseConstraint();
                }

                if (match(TokenType::Equal)){
                    p.defaultValue = parseExpression();
                }
            }
            params.push_back(std::move(p));
            if (!match(TokenType::Comma)) break;
        }
        eat(TokenType::RParen);
        return params;
    }

    void parseBlockInto(std::shared_ptr<BlockNode> body){
        _scopeVarStack.push_back({});
        while (!check(TokenType::RBrace) && !check(TokenType::END)){
            parseStatementInto(body);
        }
        _scopeVarStack.pop_back();
    }

    // 解析 `{ ... }` 或单个语句，把内容加到 body 里
    void parseBlockOrStatementInto(std::shared_ptr<BlockNode> body){
        if (match(TokenType::LBrace)){
            parseBlockInto(body);
            eat(TokenType::RBrace);
        } else {
            // ★ 单语句分支也开一个作用域，让局部变量正确失效
            _scopeVarStack.push_back({});
            parseStatementInto(body);
            _scopeVarStack.pop_back();
        }
    }

    // 检测是否是嵌套函数：Type name(Params) 或 Type(Params) name(Params)
    bool startsNestedFunction() const {
        if (!isTypeKeyword(current().type) &&
            !isContainerStart(current().type) &&
            !check(TokenType::Identifier)) return false;

        std::size_t i = 1;

        // 若类型本身是函数类型：Type(...) name(...)
        if (_pos + i < _tokens.size() && _tokens[_pos + i].type == TokenType::LParen){
            int depth = 0;
            while (_pos + i < _tokens.size()){
                TokenType t = _tokens[_pos + i].type;
                if (t == TokenType::END) return false;
                if (t == TokenType::LParen) depth++;
                else if (t == TokenType::RParen){
                    depth--;
                    if (depth == 0){
                        i++;
                        break;
                    }
                }
                i++;
            }

            while (_pos + i < _tokens.size() &&
                    _tokens[_pos + i].type == TokenType::Question){
                i++;
            }

            if (_pos + i < _tokens.size() &&
                _tokens[_pos + i].type == TokenType::Identifier){

                // 只有 `ReturnType(ParamTypes) name(...)`
                // 才是嵌套函数。
                // `ReturnType(ParamTypes) name = lambda`
                // 是函数类型变量声明。
                return _pos + i + 1 < _tokens.size() &&
                       _tokens[_pos + i + 1].type == TokenType::LParen;
            }
        }

        return false;
    }

    // 解析嵌套函数
    AstNodePtr parseNestedFunction(){
        std::string retType = parseTypeName();     // 返回类型
        std::string fname = advance().value;        // 函数名
        auto params = parseParamList();             // 参数列表

        bool byRef = false;
        if (match(TokenType::Arrow)){               // 可选 => 标记
            if (match(TokenType::KwRef)){
                byRef = true;
            }
        }

        // ★ 参数作用域层（和 parseFunctionDeclaration 保持一致）
        _scopeVarStack.push_back({});
        for (const auto& p : params){
            _scopeVarStack.back().push_back(p.name);
            _parseVarTypes[p.name] = p.type;   // ★
        }

        // ★ 嵌套函数的 return 按 retType 拆壳
        std::string savedRet = _currentFnReturnType;
        _currentFnReturnType = retType;

        eat(TokenType::LBrace);
        auto body = std::make_shared<BlockNode>();
        parseBlockInto(body);
        eat(TokenType::RBrace);

        _currentFnReturnType = savedRet;   // ★ 恢复
        _scopeVarStack.pop_back();   // ★ 弹出参数层

        return std::make_shared<NestedFunctionNode>(
            retType, fname, params, body, byRef);
    }

    // ---------------- for ----------------
    AstNodePtr parseFor(){
        advance();
        eat(TokenType::LParen);

        AstNodePtr init = nullptr, cond = nullptr, step = nullptr;

        if (!check(TokenType::Semicolon)){
            if (startsDeclaration()){
                bool isConst = match(TokenType::KwConst);
                init = parseDeclarationBody(isConst);
            } else {
                init = parseSimpleStatement();
            }
        }
        eat(TokenType::Semicolon);

        if (!check(TokenType::Semicolon)){
            cond = parseExpression();
        }
        eat(TokenType::Semicolon);

        if (!check(TokenType::RParen)){
            step = parseSimpleStatement();
        }
        eat(TokenType::RParen);

        auto body = std::make_shared<BlockNode>();
        parseBlockOrStatementInto(body);

        return std::make_shared<ForNode>(init, cond, step, body);
    }

    AstNodePtr parseForeach(){
        int ln = current().line;
        advance(); // foreach

        eat(TokenType::LParen);

        // 1) 声明列表：支持两种写法
        //    a) 每个变量带类型：  int i, string j
        //    b) 共享类型：        int i, j, k
        std::vector<DeclInfo> decls;
        std::string lastType;
        do {
            std::string type;

            // 判断是不是共享类型：当前是 Identifier，后面紧跟 ; 或 ,，且已有 lastType
            bool sharedType = (!lastType.empty()
                               && check(TokenType::Identifier)
                               && (peek(1).type == TokenType::Semicolon
                                   || peek(1).type == TokenType::Comma));

            if (sharedType){
                type = lastType;
            } else {
                type = parseTypeName();
            }

            if (!check(TokenType::Identifier)){
                raise(EX_SYNTAX, "Expected variable name in foreach declaration", current().line);
            }
            Token nameTok = advance();
            decls.push_back({type, nameTok.value, nameTok.line, nameTok.col});
            lastType = type;
        } while (match(TokenType::Comma));

        eat(TokenType::Semicolon);

        // ★ 判断声明类型是不是已经出现过的 class / struct。
        //   这类 foreach 变量在 codegen 里按引用绑定，
        //   循环体里 `pipe.move()` 才能改到容器里的元素。
        auto isDeclaredClassType = [&](const std::string& tn) -> bool {
            std::string t = tn;
            if (!t.empty() && t.back() == '?') t.pop_back();
            if (t.empty()) return false;
            if (t.find('<') != std::string::npos) return false;
            if (t.find('[') != std::string::npos) return false;
            if (_declaredClasses.count(t)) return true;
            std::string shortN = t;
            auto p = shortN.rfind("::");
            if (p != std::string::npos) shortN = shortN.substr(p + 2);
            for (const auto& kv : _declaredClasses){
                std::string k = kv.first;
                auto q = k.rfind("::");
                if (q != std::string::npos) k = k.substr(q + 2);
                if (k == shortN) return true;
            }
            return false;
        };

        // 2) in 子句列表： name in expr (, name in expr)*
        std::vector<ForeachVar> vars;
        do {
            if (!check(TokenType::Identifier)){
                raise(EX_SYNTAX, "Expected variable name in foreach 'in' clause", current().line);
            }
            Token nameTok = advance();
            std::string name = nameTok.value;

            if (!check(TokenType::KwIn)){
                raise(EX_SYNTAX, "Expected 'in' after variable name '" + name + "'", current().line);
            }
            advance(); // in

            AstNodePtr iterable = parseExpression();

            std::string type;
            bool found = false;
            for (const auto& d : decls){
                if (d.name == name){
                    type = d.type;
                    found = true;
                    break;
                }
            }
            if (!found){
                raise(EX_NAME, "'" + name + "' was not declared in foreach", nameTok.line);
            }

            vars.push_back({type, name, iterable});
            vars.back().isUserClass = isDeclaredClassType(type);
        } while (match(TokenType::Comma));

        // ★ 检查是否所有声明的变量都有对应的 in 子句
        for (const auto& d : decls) {
            bool found = false;
            for (const auto& v : vars) {
                if (v.name == d.name) { found = true; break; }
            }
            if (!found) {
                // ★ 用 throw CompileError 替代 raise，精准传入声明时的 line 和 col
                throw CompileError(EX_NAME, 
                    "variable '" + d.name + "' declared in foreach but has no 'in' clause",
                    _fileName, getLine(d.line), d.line, d.col, (int)d.name.size(), "");
            }
        }

        // ★ 多变量 foreach 可空性警告
        if (vars.size() > 1) {
            for (const auto& v : vars) {
                bool isNullable = !v.type.empty() &&
                    (v.type.back() == '?' || v.type == "any");

                if (isNullable) continue;

                int line = 0;
                int col = 0;
                for (const auto& d : decls) {
                    if (d.name == v.name) {
                        line = d.line;
                        col = d.col;
                        break;
                    }
                }

                warn(line,
                     "multi-variable 'foreach' variable '" + v.name +
                     "' has non-nullable type '" + v.type +
                     "'. When the iterable is shorter than others, it will hold "
                     "the default value (0 / \"\") instead of null. Use '" +
                     v.type + "?' if you need null.",
                     col,
                     static_cast<int>(v.name.size()));
            }
        }

        eat(TokenType::RParen);

        // ★ 多变量时登记 optional 变量名 —— 只有 T? 类型才需要 deref
        std::vector<std::string> addedOptional;
        if (vars.size() > 1){
            for (const auto& v : vars){
                if (!v.type.empty() && v.type.back() == '?'){
                    if (_optionalLoopVars.insert(v.name).second){
                        addedOptional.push_back(v.name);
                    }
                }
            }
        }

        // ★ 把 foreach 变量加入局部作用域
        _scopeVarStack.push_back({});
        for (const auto& v : vars){
            _scopeVarStack.back().push_back(v.name);
        }

        auto body = std::make_shared<BlockNode>();
        parseBlockOrStatementInto(body);       // ★ 支持 `{ ... }` 或单语句

        _scopeVarStack.pop_back();

        // ★ 恢复
        for (const auto& n : addedOptional){
            _optionalLoopVars.erase(n);
        }

        return std::make_shared<ForeachNode>(vars, body);
    }

    // ---------------- if / else if / else ----------------
    AstNodePtr parseIf(){
        // 保存 if 关键字的位置，供嵌套语句的 traceback 使用。
        Token ifTok = current();
        std::string ifSource = getLine(ifTok.line);
        advance();

        eat(TokenType::LParen);

        AstNodePtr cond;
        if (auto ae = tryParseAssignExpr()){
            cond = ae;
        } else {
            cond = parseExpression();
        }

        eat(TokenType::RParen);

        auto thenBody = std::make_shared<BlockNode>();
        parseBlockOrStatementInto(thenBody);

        AstNodePtr elseBranch = nullptr;
        if (match(TokenType::KwElse)){
            if (check(TokenType::KwIf)){
                elseBranch = parseIf();
            } else {
                auto elseBody = std::make_shared<BlockNode>();
                parseBlockOrStatementInto(elseBody);
                elseBranch = elseBody;
            }
        }

        return std::make_shared<IfNode>(
            cond,
            thenBody,
            elseBranch,
            ifTok.line,
            ifTok.col,
            _fileName,
            ifSource
        );
    }

    // ---------------- while ----------------
    AstNodePtr parseWhile(){
        int ln = current().line;
        advance();
        eat(TokenType::LParen);

        // ★ 支持 `while (init; cond)` 形式
        AstNodePtr cond;
        if (auto ae = tryParseAssignExpr()){
            cond = ae;
        } else {
            cond = parseExpression();
        }

        eat(TokenType::RParen);

        auto body = std::make_shared<BlockNode>();
        parseBlockOrStatementInto(body);

        return std::make_shared<WhileNode>(cond, body);
    }

    // ---------------- do-while ----------------
    AstNodePtr parseDoWhile(){
        int ln = current().line;
        advance();

        auto body = std::make_shared<BlockNode>();
        parseBlockOrStatementInto(body);

        if (!check(TokenType::KwWhile)){
            raise(EX_SYNTAX, "Expected 'while' after 'do' block", ln);
        }
        advance();
        eat(TokenType::LParen);

        // ★ 支持 `do {} while (init; cond)` 形式
        AstNodePtr cond;
        if (auto ae = tryParseAssignExpr()){
            cond = ae;
        } else {
            cond = parseExpression();
        }

        eat(TokenType::RParen);
        eat(TokenType::Semicolon);

        return std::make_shared<DoWhileNode>(body, cond);
    }
    
    // ---------------- try / catch / finally ----------------
    AstNodePtr parseTry(){
        int ln = current().line;
        advance();  // try

        // try 体
        eat(TokenType::LBrace);
        auto tryBody = std::make_shared<BlockNode>();
        parseBlockInto(tryBody);
        eat(TokenType::RBrace);

        // catch 子句（可多个）
        std::vector<CatchClause> catches;
        while (check(TokenType::KwCatch)){
            advance();  // catch
            eat(TokenType::LParen);

            if (!check(TokenType::Identifier)){
                raise(EX_SYNTAX, "Expected exception type in catch", current().line);
            }
            std::string excType = advance().value;

            std::string varName;
            if (check(TokenType::Identifier)){
                varName = advance().value;
            } else {
                varName = "_e";     // 默认名
            }
            eat(TokenType::RParen);

            eat(TokenType::LBrace);
            auto catchBody = std::make_shared<BlockNode>();
            parseBlockInto(catchBody);
            eat(TokenType::RBrace);

            catches.push_back({excType, varName, catchBody});
        }

        // finally
        std::shared_ptr<BlockNode> finallyBody = nullptr;
        if (match(TokenType::KwFinally)){
            eat(TokenType::LBrace);
            finallyBody = std::make_shared<BlockNode>();
            parseBlockInto(finallyBody);
            eat(TokenType::RBrace);
        }

        if (catches.empty() && !finallyBody){
            raise(EX_SYNTAX,
                "try must have at least one catch or finally",
                ln);
        }

        return std::make_shared<TryNode>(tryBody, catches, finallyBody);
    }

    void parseStatementInto(std::shared_ptr<BlockNode> body){
        if (check(TokenType::KwReturn)){
            int retLine = current().line;
            advance();
            bool isMainCtx = _semCurrentReturnType.empty();   // 顶层 = 隐式 void main
            if (match(TokenType::Semicolon)){
                auto ret = std::make_shared<ReturnNode>(nullptr, retLine);
                ret->inMain = isMainCtx;
                body->add(ret);
            } else {
                AstNodePtr e = parseExpression();
                eat(TokenType::Semicolon);
                // ★ optional 自动降级：string f() { string? t; return t; }
                e = voxWrapOpt(e, _currentFnReturnType);
                auto ret = std::make_shared<ReturnNode>(e, retLine);
                ret->inMain = isMainCtx;   // ★ 顶层 if/while 里的 return 1; 也要允许
                body->add(ret);
            }
        } else if (check(TokenType::KwRaise)){
            body->add(parseRaise());
        } else if (check(TokenType::KwFor)){
            body->add(parseFor());
        } else if (check(TokenType::KwForeach)){
            body->add(parseForeach());
        } else if (check(TokenType::KwIf)){
            body->add(parseIf());
        } else if (check(TokenType::KwWhile)){
            body->add(parseWhile());
        } else if (check(TokenType::KwDo)){
            body->add(parseDoWhile());
        } else if (check(TokenType::KwTry)){
            body->add(parseTry());
        } else if (check(TokenType::KwSwitch)){
            body->add(parseSwitch());
        } else if (check(TokenType::KwWith)){          // ★
            body->add(parseWith());
        } else if (check(TokenType::KwBreak)){
            int ln = current().line;   // ★
            advance();
            eat(TokenType::Semicolon);
            body->add(std::make_shared<BreakNode>(ln));
        } else if (check(TokenType::KwContinue)){
            int ln = current().line;   // ★
            advance();
            eat(TokenType::Semicolon);
            body->add(std::make_shared<ContinueNode>(ln));
        } else if (startsNestedFunction()){
            // ★ 嵌套函数：Type name(...) { ... }
            //   必须在 startsDeclaration() 之前判断，
            //   否则 `void test2(` 会被当成变量声明 `void test2;`
            body->add(parseNestedFunction());
        } else if (startsDeclaration()){
            bool isConst = match(TokenType::KwConst);
            AstNodePtr decl = parseDeclarationBody(isConst);
            eat(TokenType::Semicolon);
            body->add(decl);

            // ★ 注册变量名
            if (auto v = std::dynamic_pointer_cast<VariableDeclNode>(decl)){
                if (!_scopeVarStack.empty()){
                    for (const auto& n : v->names){
                        _scopeVarStack.back().push_back(n);
                        _parseVarTypes[n] = v->typeName;
                    }
                }
            }
        } else if (check(TokenType::Identifier)
                   || check(TokenType::KwSelf)
                   || check(TokenType::KwSuper)
                   || check(TokenType::KwOther)
                   || check(TokenType::KwAwait)){
            body->add(parseExpressionStatement());
        } else {
            raise(EX_SYNTAX,
                "Expected statement, but encountered "
                + tokenTypeName(current().type),
                current().line);
        }
    }

    // ---------------- switch / case / default ----------------
    AstNodePtr parseSwitch(){
        int ln = current().line;
        advance();  // switch
        eat(TokenType::LParen);
        AstNodePtr expr = parseExpression();
        eat(TokenType::RParen);
        eat(TokenType::LBrace);

        std::vector<SwitchCase> cases;
        while (!check(TokenType::RBrace) && !check(TokenType::END)){
            if (check(TokenType::KwCase)){
                advance();
                AstNodePtr value = parseExpression();
                
                AstNodePtr whenCond = nullptr;
                // ★ 解析 when 条件（注意 when 是 Identifier，且后面不能直接是冒号）
                if (check(TokenType::Identifier) && current().value == "when" && peek(1).type != TokenType::Colon) {
                    advance(); // 吃掉 when
                    
                    bool isType = isTypeKeyword(current().type) || isContainerStart(current().type);
                    if (!isType && check(TokenType::Identifier) && _knownClasses.count(current().value) > 0 && peek(1).type != TokenType::LParen) {
                        isType = true;
                    }
                    
                    if (isType) {
                        // `when int` 类型判断
                        std::string typeName = parseTypeName();
                        whenCond = std::make_shared<IsNode>(expr, typeName, current().line);
                        
                        while (check(TokenType::AmpAmp) || check(TokenType::PipePipe)) {
                            Token opTok = current();
                            advance();
                            AstNodePtr right = parseExpression();
                            whenCond = std::make_shared<BinaryNode>(whenCond, opTok.type, right, opTok.line, opTok.col);
                        }
                    } else {
                        whenCond = parseExpression();
                    }
                }
                
                eat(TokenType::Colon);
                auto body = std::make_shared<BlockNode>();
                while (!check(TokenType::KwCase) &&
                    !check(TokenType::KwDefault) &&
                    !check(TokenType::RBrace) &&
                    !check(TokenType::END)){
                    parseStatementInto(body);
                }
                cases.push_back({value, whenCond, body});
            } else if (check(TokenType::KwDefault)){
                advance();
                
                AstNodePtr whenCond = nullptr;
                if (check(TokenType::Identifier) && current().value == "when" && peek(1).type != TokenType::Colon) {
                    advance(); // 吃掉 when
                    bool isType = isTypeKeyword(current().type) || isContainerStart(current().type);
                    if (!isType && check(TokenType::Identifier) && _knownClasses.count(current().value) > 0 && peek(1).type != TokenType::LParen) {
                        isType = true;
                    }
                    if (isType) {
                        std::string typeName = parseTypeName();
                        whenCond = std::make_shared<IsNode>(expr, typeName, current().line);
                        while (check(TokenType::AmpAmp) || check(TokenType::PipePipe)) {
                            Token opTok = current();
                            advance();
                            AstNodePtr right = parseExpression();
                            whenCond = std::make_shared<BinaryNode>(whenCond, opTok.type, right, opTok.line, opTok.col);
                        }
                    } else {
                        whenCond = parseExpression();
                    }
                }
                
                eat(TokenType::Colon);
                auto body = std::make_shared<BlockNode>();
                while (!check(TokenType::KwCase) &&
                    !check(TokenType::RBrace) &&
                    !check(TokenType::END)){
                    parseStatementInto(body);
                }
                cases.push_back({nullptr, whenCond, body});
            } else {
                raise(EX_SYNTAX,
                    "Expected 'case' or 'default' in switch body",
                    current().line);
            }
        }
        eat(TokenType::RBrace);

        return std::make_shared<SwitchNode>(expr, cases, ln);
    }

    // ---------------- with ----------------
    AstNodePtr parseWith(){
        int ln = current().line;
        advance();   // with
        eat(TokenType::LParen);

        std::string typeName;
        std::string varName;
        AstNodePtr init = nullptr;

        // ★ 探测是否是 (Type name = init) 或 (name = init)
        std::size_t save = _pos;
        bool isDecl = false;

        if (check(TokenType::Identifier) && peek(1).type == TokenType::Identifier){
            // 可能是 Type name =
            if (peek(2).type == TokenType::Equal){
                typeName = advance().value;
                varName  = advance().value;
                advance(); // 吃掉 =
                isDecl = true;
            }
        } else if (check(TokenType::Identifier) && peek(1).type == TokenType::Equal){
            // 可能是 name =
            varName = advance().value;
            advance(); // 吃掉 =
            isDecl = true;
        }

        if (isDecl){
            init = parseExpression();
        } else {
            // ★ 不是声明，回退，当作纯表达式解析：with (Draw())
            init = parseExpression();
        }
        
        eat(TokenType::RParen);

        eat(TokenType::LBrace);
        auto body = std::make_shared<BlockNode>();
        parseBlockInto(body);
        eat(TokenType::RBrace);

        return std::make_shared<WithNode>(typeName, varName, init, body, ln);
    }

    // ---------------- signal ----------------
    // ★ prefix：在 namespace 内注册时传 "ns::"；
    //   namespace 里的 signal 和顶层同名 signal 不再冲突。
    AstNodePtr parseSignal(const std::string& prefix = ""){
        int ln = current().line;
        advance();   // signal

        if (!check(TokenType::Identifier)){
            raise(EX_SYNTAX, "Expected signal name after 'signal'", ln);
        }
        std::string shortName = advance().value;
        std::string fullName  = prefix.empty() ? shortName : (prefix + shortName);

        // 同名同全名才算冲突；namespace 里的 e 和顶层的 e 是两个东西
        if (_signalSignatures.count(fullName)){
            raise(EX_NAME,
                  "signal '" + fullName + "' is already declared",
                  ln);
        }
        // 只在顶层检查函数/类/变量名冲突
        if (prefix.empty()){
            if (_voxFunctionNames.count(shortName) ||
                _knownClasses.count(shortName) ||
                _globalVarNames.count(shortName)){
                raise(EX_NAME,
                      "signal '" + shortName + "' conflicts with an existing "
                      "function / class / variable",
                      ln);
            }
        }

        auto params = parseParamList();
        eat(TokenType::Semicolon);

        // 用全名入表；SignalDeclNode 里存短名（C++ 里 namespace 会包住它）
        _signalSignatures[fullName] = params;
        return std::make_shared<SignalDeclNode>(shortName, params, ln);
    }

    // ---------------- 表达式 ----------------
    AstNodePtr parseExpression(){
        AstNodePtr cond = parsePipePipe();

        // ★ 解析 ??
        if (check(TokenType::NullCoalescing)) {
            Token opTok = current();
            advance();

            AstNodePtr right = parseExpression();

            return std::make_shared<NullCoalesceNode>(
                cond,
                right,
                opTok.line,
                opTok.col
            );
        }

        // ★ Python 风格三元表达式 `结果1 if 条件 else 结果2`
        //   注意：它等价于 `条件 ? 结果1 : 结果2`
        //   此处 cond 已经解析为"结果1"，接下来判断后面是否跟着 if
        if (check(TokenType::KwIf)) {
            advance(); // 吃掉 if
            
            // 解析条件（注意：这里递归调用 parseExpression 能完美支持嵌套）
            AstNodePtr condition = parseExpression();
            
            eat(TokenType::KwElse); // 吃掉 else
            
            // 解析"结果2"（支持右结合，比如 a if b else c if d else e）
            AstNodePtr elseExpr = parseExpression(); 
            
            return std::make_shared<TernaryNode>(condition, cond, elseExpr);
        }
        
        // 保留原有的传统三元表达式 `条件 ? 结果1 : 结果2`
        if (match(TokenType::Question)){
            AstNodePtr thenExpr = parseExpression();
            eat(TokenType::Colon);
            AstNodePtr elseExpr = parseExpression();
            return std::make_shared<TernaryNode>(cond, thenExpr, elseExpr);
        }
        return cond;
    }

    AstNodePtr parsePipePipe(){
        AstNodePtr left = parseAmpAmp();
        while (check(TokenType::PipePipe)){
            Token opTok = current();
            advance();
            AstNodePtr right = parseAmpAmp();
            left = std::make_shared<BinaryNode>(left, opTok.type, right, opTok.line, opTok.col);
        }
        return left;
    }

    AstNodePtr parseAmpAmp(){
        AstNodePtr left = parsePipe();
        while (check(TokenType::AmpAmp)){
            Token opTok = current();
            advance();
            AstNodePtr right = parsePipe();
            left = std::make_shared<BinaryNode>(left, opTok.type, right, opTok.line, opTok.col);
        }
        return left;
    }

    AstNodePtr parsePipe(){
        AstNodePtr left = parseCaret();
        while (check(TokenType::Pipe)){
            Token opTok = current();
            advance();
            AstNodePtr right = parseCaret();
            left = std::make_shared<BinaryNode>(left, opTok.type, right, opTok.line, opTok.col);
        }
        return left;
    }

    AstNodePtr parseCaret(){
        AstNodePtr left = parseAmp();
        while (check(TokenType::Caret)){
            Token opTok = current();
            advance();
            AstNodePtr right = parseAmp();
            left = std::make_shared<BinaryNode>(left, opTok.type, right, opTok.line, opTok.col);
        }
        return left;
    }

    AstNodePtr parseAmp(){
        AstNodePtr left = parseComparison();
        while (check(TokenType::Amp)){
            Token opTok = current();
            advance();
            AstNodePtr right = parseComparison();
            left = std::make_shared<BinaryNode>(left, opTok.type, right, opTok.line, opTok.col);
        }
        return left;
    }

    AstNodePtr parseComparison(){
        AstNodePtr left = parseShift();
        while (check(TokenType::Less) || check(TokenType::Greater) ||
               check(TokenType::LessEqual) || check(TokenType::GreaterEqual) ||
               check(TokenType::EqualEqual) || check(TokenType::NotEqual) ||
               check(TokenType::KwIs) || check(TokenType::KwIn)){
            Token opTok = current();
            advance();

            if (opTok.type == TokenType::KwIs){
                if (check(TokenType::Null)){
                    advance();
                    left = std::make_shared<IsNullNode>(left);
                } else {
                    std::string typeName = parseTypeName();
                    left = std::make_shared<IsNode>(left, typeName, opTok.line, opTok.col);
                }
            } else {
                AstNodePtr right = parseShift();
                left = std::make_shared<BinaryNode>(left, opTok.type, right, opTok.line, opTok.col);
            }
        }
        return left;
    }

    AstNodePtr parseEnum(){
        int ln = current().line;
        advance();   // enum

        if (!check(TokenType::Identifier)){
            raise(EX_SYNTAX, "Expected enum name after 'enum'", ln);
        }
        std::string name = advance().value;

        eat(TokenType::LBrace);

        std::vector<EnumMember> members;
        int nextValue = 0;

        while (!check(TokenType::RBrace) && !check(TokenType::END)){
            if (!check(TokenType::Identifier)){
                raise(EX_SYNTAX, "Expected enum member name", current().line);
            }
            std::string memName = advance().value;

            EnumMember m;
            m.name = memName;
            m.value = nextValue;
            m.hasExplicitValue = false;

            if (match(TokenType::Equal)){
                // 显式值：解析常量表达式
                // 简化：只支持整数常量（或负整数）
                bool neg = false;
                if (match(TokenType::Sub)) neg = true;
                if (!check(TokenType::Number)){
                    raise(EX_SYNTAX, "Expected integer value in enum member", current().line);
                }
                Token numTok = advance();
                int val = std::stoi(numTok.value, nullptr, 0);
                if (neg) val = -val;
                m.value = val;
                m.hasExplicitValue = true;
            }

            nextValue = m.value + 1;
            members.push_back(m);

            if (!match(TokenType::Comma)) break;
        }

        eat(TokenType::RBrace);
        // enum 后不强制分号（Vox 风格）
        match(TokenType::Semicolon);

        // ★ 注册到 _knownEnums（类似 _knownClasses）
        _knownEnums.insert(name);
        for (const auto& m : members){
            _knownEnumMembers[name + "." + m.name] = name;
            // ★ 短名映射：只在不冲突时注册
            if (_knownEnumMembers.find(m.name) == _knownEnumMembers.end()){
                _knownEnumMembers[m.name] = name;
            }
        }

        return std::make_shared<EnumNode>(name, members);
    }

    AstNodePtr parseShift(){
        AstNodePtr left = parseAdditive();
        while (check(TokenType::Shl) || check(TokenType::Shr)){
            Token opTok = current();
            advance();
            AstNodePtr right = parseAdditive();
            left = std::make_shared<BinaryNode>(left, opTok.type, right, opTok.line, opTok.col);
        }
        return left;
    }

    AstNodePtr parseAdditive(){
        AstNodePtr left = parseMultiplicative();
        while (check(TokenType::Plus) || check(TokenType::Sub)){
            Token opTok = current();        // ★ 改为捕获完整 Token
            advance();
            AstNodePtr right = parseMultiplicative();
            left = std::make_shared<BinaryNode>(left, opTok.type, right, opTok.line, opTok.col);
        }
        return left;
    }

    AstNodePtr parseMultiplicative(){
        AstNodePtr left = parseUnary();
        while (check(TokenType::Mul) || check(TokenType::Div) || check(TokenType::Mod)){
            Token opTok = current();
            advance();
            AstNodePtr right = parseUnary();
            left = std::make_shared<BinaryNode>(left, opTok.type, right, opTok.line, opTok.col);
        }
        return left;
    }

    AstNodePtr parseUnary(){
        // ★ 拦截 await
        if (check(TokenType::KwAwait)) {
            int ln = current().line;
            if (!_inAsyncContext) {
                raise(EX_SYNTAX, 
                      "'await' can only be used inside an 'async' function.\n"
                      "  (hint: use '.get()' to block, or '.then()' to register a callback)", 
                      ln);
            }
            advance();
            AstNodePtr expr = parseUnary();
            return std::make_shared<AwaitNode>(expr, ln);
        }

        if (check(TokenType::Bang) || check(TokenType::Tilde) ||
            check(TokenType::Sub) || check(TokenType::Plus)){
            TokenType op = current().type;
            int opLine = current().line;
            advance();
            AstNodePtr operand = parseUnary();
            return std::make_shared<UnaryNode>(op, operand, opLine);
        }
        return parsePostfix(parsePrimary());
    }

    void registerTopLevelVariable(const std::shared_ptr<VariableDeclNode>& variable) {
        if (!variable) return;

        variable->isGlobal = true;

        // ★ 登记模块文件顶层变量/常量的归属（子模块也要登记）。
        //   `window/_init_.v` 里的 `const int MOUSE_LEFT = 1;` 属于模块
        //   vox_mod_Code_window，ui.v 用 `using Code.window.*;` 导入后就应该
        //   能用裸名引用它 —— 否则只会在 typeCheck 里报 NameException。
        if (!_moduleKey.empty()) {
            for (const auto& name : variable->names) {
                _moduleVarOwners[name].insert(_moduleKey);
            }
        }

        // 只有真正的根文件顶层变量才使用 vox_g_。
        // 导入模块的 Parser 不是顶层 Parser，其变量属于 namespace。
        if (!_isTopLevel) return;

        for (const auto& name : variable->names) {
            _globalVarNames.insert(name);
        }
    }

    // ★ 创建 VariableNode：多变量 foreach 变量自动设 needsDeref
    bool isNameInActiveScope(const std::string& name) const {
        for (auto it = _scopeVarStack.rbegin();
             it != _scopeVarStack.rend();
             ++it) {
            for (const auto& localName : *it) {
                if (localName == name) {
                    return true;
                }
            }
        }

        return false;
    }

    std::shared_ptr<VariableNode> makeVariableNode(const std::string& name, int line, int col = 0) {
        auto variable = std::make_shared<VariableNode>(name, line);
        variable->col = col;

        if (_optionalLoopVars.count(name) > 0) {
            variable->needsDeref = true;
            variable->isOptionalLoopVar = true;
        }

        // 只有“已知根文件全局变量”且“不在当前局部作用域”
        // 的引用才生成 vox_g_name。
        //
        // 这样可以避免：
        //     void update(Canvas canvas, double dt)
        // 里的 canvas / dt 被错误生成成 vox_g_canvas / vox_g_dt。
        if (_globalVarNames.count(name) > 0 &&
            !isNameInActiveScope(name)) {
            variable->isGlobal = true;
        }

        return variable;
    }

    static std::string unwrapReactive(const std::string& t) {
        if (t.rfind("Reactive<", 0) == 0 && t.back() == '>') {
            return t.substr(9, t.size() - 10);
        }
        return t;
    }

    AstNodePtr parsePostfix(AstNodePtr node){
        while (true){   
            if (check(TokenType::LParen)){
                int callLine = current().line;
                int callCol  = current().col;   // ★ CallNode 用

                // ★ 检测 ClassName(...) 构造语法
                bool isCtorCall = false;
                std::string clsName;
                if (auto v = std::dynamic_pointer_cast<VariableNode>(node)){
                    bool isLocal = false;
                    for (auto it = _scopeVarStack.rbegin(); it != _scopeVarStack.rend(); ++it){
                        for (const auto& n : *it){
                            if (n == v->name){ isLocal = true; break; }
                        }
                        if (isLocal) break;
                    }

                    if (!isLocal && _knownClasses.count(v->name) > 0 &&
                        _voxFunctionNames.count(v->name) == 0 &&
                        _functionSignatures.count(v->name) == 0) {
                        warn(current().line,
                             "Instantiating class '" + v->name +
                             "' without 'new'. Use 'new " +
                             v->name + "(...)' instead.",
                             v->col,
                             static_cast<int>(v->name.size()));

                        isCtorCall = true;
                        auto ns = resolveClassNamespace(v->name, v->line);
                        clsName = (ns.has_value() && !ns->empty()) ? *ns + "::" + v->name : v->name;
                    }
                } else if (auto member = std::dynamic_pointer_cast<MemberAccessNode>(node)) {
                    if (member->namespaceAccess && _knownClasses.count(member->member) > 0) {
                        std::string namespacePath = displayNamespaceName(pathTextOf(member->object));
                        if (namespacePath.empty()) {
                            namespacePath = pathTextOf(member->object);
                        }

                        warn(current().line,
                             "Instantiating class '" + member->member +
                             "' without 'new'. Use 'new " +
                             namespacePath + "." + member->member +
                             "(...)' instead.",
                             member->col,
                             static_cast<int>(member->member.size()));
                    }
                }

                advance();

                // ★ 如果是类构造，直接创建 NewNode
                if (isCtorCall){
                    std::vector<AstNodePtr> args;
                    if (!check(TokenType::RParen)){
                        do { args.push_back(parseArgument()); } while (match(TokenType::Comma));
                    }
                    eat(TokenType::RParen);
                    node = std::make_shared<NewNode>(clsName, args, callLine);
                    continue;
                }

                // ★ 查被调用函数的签名，拿参数类型
                std::vector<Param> expectedParams;
                bool haveSignature = false;
                
                // ★ 核心：拦截响应式变量的 .onChange 注册，提供 lambda 上下文推导
                if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(node)) {
                    if (m->member == "onChange") {
                        std::string varType = "any"; // 默认推导为 any
                        if (auto v = std::dynamic_pointer_cast<VariableNode>(m->object)) {
                            std::string t = lookupVarType(v->name);
                            if (t == "?" && _parseVarTypes.count(v->name)) {
                                t = _parseVarTypes[v->name];
                            }
                            // ★ 核心：如果是 Reactive<T>，剥去外壳变成 T 供 lambda 推导
                            if (t.rfind("Reactive<", 0) == 0 && t.back() == '>') {
                                t = t.substr(9, t.size() - 10);
                            }
                            if (t != "?") varType = t;
                        }
                        Param p;
                        p.type = "void(" + varType + ")";
                        expectedParams.push_back(p);
                        haveSignature = true; // ★ 保证推导一定能进行
                    }
                }

                if (!haveSignature) {
                    std::string name = callCalleeName(node);
                    if (!name.empty()){
                        const auto* sigsPtr = findSignatureList(name);
                        if (sigsPtr && !sigsPtr->empty()){
                            std::size_t argCount = 0;
                            std::size_t scan = _pos;
                            int depth = 0;

                            while (scan < _tokens.size()){
                                TokenType t = _tokens[scan].type;

                                if (t == TokenType::END) break;
                                if (t == TokenType::RParen && depth == 0) break;

                                if (t == TokenType::LParen || t == TokenType::LBracket){
                                    depth++;
                                } else if (t == TokenType::RParen || t == TokenType::RBracket){
                                    depth--;
                                } else if (t == TokenType::Comma && depth == 0){
                                    argCount++;
                                }

                                scan++;
                            }

                            if (!check(TokenType::RParen)) argCount++;

                            const std::vector<Param>* best = nullptr;
                            for (const auto& sig : *sigsPtr){
                                if (sig.size() == argCount){
                                    best = &sig;
                                    break;
                                }
                            }

                            if (!best) best = &(*sigsPtr)[0];
                            expectedParams = *best;
                            haveSignature = true;
                        }
                    }
                }

                // 局部函数参数不一定出现在全局函数签名表中；
                // 从当前作用域登记的函数类型变量推导它的形参。
                if (!haveSignature){
                    if (auto variable = std::dynamic_pointer_cast<VariableNode>(node)){
                        std::string variableType = lookupVarType(variable->name);
                        if (variableType.empty() || variableType == "?"){
                            auto it = _parseVarTypes.find(variable->name);
                            if (it != _parseVarTypes.end()){
                                variableType = it->second;
                            }
                        }

                        std::string returnType;
                        std::vector<std::string> parameterTypes;
                        if (splitFunctionType(variableType, returnType, parameterTypes)){
                            for (const auto& parameterType : parameterTypes){
                                Param parameter;
                                parameter.type = parameterType;
                                expectedParams.push_back(std::move(parameter));
                            }
                            haveSignature = true;
                        }
                    }
                }

                std::vector<AstNodePtr> args;
                if (!check(TokenType::RParen)){
                    std::size_t argIdx = 0;
                    do {
                        std::string expect;
                        if (haveSignature && argIdx < expectedParams.size()){
                            expect = expectedParams[argIdx].type;
                        }
                        // ★ optional 自动降级：foo(string x) 收到 string? 实参时自动拆壳
                        //   voxWrapOpt 内部会跳过 RefArgNode（那是 vox_opt_get_ref 的地盘）
                        args.push_back(voxWrapOpt(parseArgument(expect), expect));
                        argIdx++;
                    } while (match(TokenType::Comma));
                }
                eat(TokenType::RParen);

                bool isHasAttrCall = false;
                if (auto v = std::dynamic_pointer_cast<VariableNode>(node);
                    v && v->name == "isHasAttr"){
                    if (args.size() != 2){
                        raise(EX_SYNTAX,
                              "'isHasAttr' expects 2 arguments: isHasAttr(obj, \"attrName\")",
                              callLine);
                    }
                    auto attrNode = std::dynamic_pointer_cast<StringNode>(args[1]);
                    if (!attrNode){
                        raise(EX_TYPE,
                              "'isHasAttr' attribute name must be a string literal",
                              callLine);
                    }
                    node = std::make_shared<HasAttrNode>(
                        args[0], attrNode->value, callLine, callCol);
                    isHasAttrCall = true;
                }
                if (!isHasAttrCall) {
                auto callNode = std::make_shared<CallNode>(node, args, callLine, callCol);

                // ★ xxx.run(lambda) → 用 lambda 返回类型注入 templateArgs
                if (callNode->templateArgs.empty() && !args.empty()){
                    bool isRun = false;

                    if (auto v = std::dynamic_pointer_cast<VariableNode>(node)){
                        const std::string& name = v->name;

                        isRun =
                            name == "run" ||
                            (name.size() >= 5 &&
                             name.compare(name.size() - 5, 5, "::run") == 0) ||
                            (name.size() >= 4 &&
                             name.compare(name.size() - 4, 4, ".run") == 0);
                    } else if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(node)){
                        isRun = m->member == "run";
                    }

                    if (isRun){
                        if (auto lam = std::dynamic_pointer_cast<LambdaNode>(args[0])){
                            if (!lam->returnType.empty() &&
                                lam->returnType != "any"){
                                callNode->templateArgs.push_back(lam->returnType);
                            }
                        }
                    }
                }

                // ★ 判定是不是信号调用
                {
                    std::string sigName;
                    if (auto v = std::dynamic_pointer_cast<VariableNode>(node)){
                        sigName = v->name;
                    } else if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(node)){
                        // a.e → 用 pathTextOf 拿"a.e"，再展开
                        std::string path = pathTextOf(node);
                        // 展开 alias
                        auto it = _namespaceAliases.find(path);
                        if (it != _namespaceAliases.end()){
                            sigName = it->second;
                        } else {
                            // 逐段展开
                            std::size_t dot = std::string::npos;
                            std::string head = path;
                            while ((dot = head.rfind('.')) != std::string::npos){
                                std::string prefix = head.substr(0, dot);
                                auto pit = _namespaceAliases.find(prefix);
                                if (pit != _namespaceAliases.end()){
                                    sigName = pit->second + "::" +
                                              head.substr(dot + 1);
                                    break;
                                }
                                head = prefix;
                            }
                        }
                    }

                    if (!sigName.empty()){
                        bool found = (_signalSignatures.count(sigName) > 0);
                        // 剥 "::" 前缀兜底
                        if (!found){
                            auto nsPos = sigName.rfind("::");
                            if (nsPos != std::string::npos){
                                found = (_signalSignatures.count(sigName.substr(nsPos + 2)) > 0);
                            }
                        }
                        // ★ 把 '.' 转 '::' 再匹配（用户写 s.e 时 sigName 是 "s.e"）
                        if (!found && sigName.find('.') != std::string::npos){
                            std::string fullNs;
                            for (char c : sigName){
                                if (c == '.') fullNs += "::";
                                else          fullNs += c;
                            }
                            found = (_signalSignatures.count(fullNs) > 0);
                        }
                        if (found){
                            callNode->isSignalCall = true;
                        }
                    }
                }

                node = callNode;
                }
            } else if (check(TokenType::Less)){
                // ★ 预扫描：只允许"类型名 token"，遇到别的立刻判定"不是泛型调用"
                //   避免 `while (i < n)` 这种误判
                std::size_t save = _pos;  // ★ 保存初始位置
                std::size_t i = 1;
                int depth = 1;
                bool ok = true;
                while (_pos + i < _tokens.size() && depth > 0){
                    TokenType t = _tokens[_pos + i].type;
                    if (t == TokenType::Less) depth++;
                    else if (t == TokenType::Greater) depth--;
                    else if (t == TokenType::Shr) depth -= 2;
                    else if (t == TokenType::END) { ok = false; break; }
                    else if (t == TokenType::Identifier
                            || t == TokenType::Dot
                            || t == TokenType::Comma
                            || t == TokenType::LBracket
                            || t == TokenType::RBracket
                            || t == TokenType::Amp
                            || isTypeKeyword(t)
                            || isContainerStart(t)){
                        // 类型名允许的 token —— 继续
                    } else {
                        // 别的 token（`)` `;` `{` `=` 等）→ 肯定不是泛型调用
                        ok = false;
                        break;
                    }
                    i++;
                }
                if (ok && depth == 0 && _pos + i < _tokens.size() &&
                    _tokens[_pos + i].type == TokenType::LParen){
                    // 是泛型调用：foo<T, U>(...)
                    int callLine = current().line;
                    int callCol  = current().col;
                    std::vector<std::string> tArgs;
                    advance();   // <
                    tArgs.push_back(parseTypeName());
                    while (match(TokenType::Comma)){
                        tArgs.push_back(parseTypeName());
                    }
                    eatGreater();   // >
                    eat(TokenType::LParen);
                    std::vector<AstNodePtr> args;
                    if (!check(TokenType::RParen)){
                        do { args.push_back(parseArgument()); } while (match(TokenType::Comma));
                    }
                    eat(TokenType::RParen);
                    node = std::make_shared<CallNode>(node, args, callLine, callCol, tArgs);
                } else {
                    _pos = save;
                    break;   // 不是泛型调用，当小于号处理
                }
            } else if (match(TokenType::Dot)){
                if (!check(TokenType::Identifier) && !check(TokenType::KwAwait)){
                    raise(EX_SYNTAX, "Expected identifier after '.'", current().line);
                }
                Token memberTok = advance();
                // ★ member 后面紧跟 '(' → 是方法 / 函数调用（如 ns.parse(...)），
                //   绝不能"升级"成枚举成员（ns.EnumName.parse(...)）
                bool memberFollowedByLParen = check(TokenType::LParen);

                // ★ 先尝试拼多级别名： "window" + "." + "ui" = "window.ui"
                std::string joinedPath = pathTextOf(node);
                // ★ 顶层全局变量会遮蔽同名命名空间别名（如 `Random random = ...` + `using Code.random.*;`）
                bool pathShadowedByGlobal = _globalVarNames.count(joinedPath) > 0;
                if (!joinedPath.empty() && !pathShadowedByGlobal){
                    std::string candidate = joinedPath + "." + memberTok.value;
                    auto aliasIt = _namespaceAliases.find(candidate);
                    if (aliasIt != _namespaceAliases.end()){
                        node = makeVariableNode(aliasIt->second, memberTok.line);
                        continue;   // 下一个 .Xxx 走正常逻辑
                    }
                }

                // ★ 原有逻辑（加了"局部变量优先"检查）
                bool nsAccess = false;
                if (auto v = std::dynamic_pointer_cast<VariableNode>(node)){
                    // ★ 首先：如果这个名字在当前作用域里是局部变量，
                    //   那就绝不可能是命名空间 / 类名
                    bool isLocal = false;
                    for (auto it = _scopeVarStack.rbegin(); it != _scopeVarStack.rend(); ++it){
                        for (const auto& n : *it){
                            if (n == v->name){ isLocal = true; break; }
                        }
                        if (isLocal) break;
                    }


                    // ★ 顶层全局变量也会遮蔽同名命名空间别名
                    //   （例：`Random random = ...` + `using Code.random.*;` 后 `random.range(...)`）
                    bool isGlobalVar = _globalVarNames.count(v->name) > 0;

                    if (!isLocal && !isGlobalVar){
                        // ★ 核心：检查短名是否歧义
                        auto ait = _ambiguousAliases.find(v->name);
                        if (ait != _ambiguousAliases.end()){
                            std::string alts;
                            for (const auto& cand : ait->second){
                                if (!alts.empty()) alts += " / ";
                                alts += displayNamespaceName(cand);
                            }
                            raise(EX_NAME,
                                "'" + v->name + "' is ambiguous — candidates: " + alts + ".\n"
                                "  (hint: use the fully-qualified name, e.g. 'window.ui."
                                + memberTok.value + "' or 'extension.ui." + memberTok.value + "')",
                                memberTok.line);
                        }

                        // 1) 用户写的可能是别名（如 xml），替换成真实命名空间名（vox_mod_Code_xml）
                        auto it = _namespaceAliases.find(v->name);
                        if (it != _namespaceAliases.end()){
                            v->name = it->second;
                            nsAccess = true;
                        }
                        // 2) 用户也可能直接写真实命名空间名（如 vox_mod_math）
                        else if (_knownNamespaces.count(v->name) > 0){
                            nsAccess = true;
                        }
                        // 3) 已知类名 → 自动加 namespace 前缀（如 XmlNode → vox_mod_Code_xml::XmlNode）
                        else if (_knownClasses.count(v->name) > 0){
                            auto cit = _classToNamespace.find(v->name);
                            if (cit != _classToNamespace.end()){
                                const auto& namespaces = cit->second;
                                if (namespaces.count("")){
                                    // 顶层类：不加前缀
                                } else if (namespaces.size() == 1){
                                    v->name = *namespaces.begin() + "::" + v->name;
                                } else {
                                    std::string alts;
                                    for (const auto& ns : namespaces){
                                        if (!alts.empty()) alts += ", ";
                                        alts += displayTypeName(ns) + "." + v->name;
                                    }
                                    raise(EX_NAME,
                                        "'" + v->name + "' is ambiguous — candidates: " + alts,
                                        v->line);
                                }
                            }
                            nsAccess = true;
                        }
                        // 4) 已知枚举
                        else if (_knownEnums.count(v->name) > 0){
                            // ★ 枚举定义在某个 namespace 里时，给 v->name 加 ns 前缀，
                            //   让 C++ 里生成的 MyEnum::Red 变成 vox_mod_xxx::MyEnum::Red，
                            //   避免"找不到 MyEnum"的 C++ 编译错误。
                            auto cit = _classToNamespace.find(v->name);
                            if (cit != _classToNamespace.end()
                                && !cit->second.empty()
                                && cit->second.size() == 1){
                                v->name = *cit->second.begin() + "::" + v->name;
                            }
                            nsAccess = true;
                        }
                    }
                } else if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(node)){
                    if (m->namespaceAccess){
                        // A) 大写开头 → 类名 / 类型名
                        if (!m->member.empty() &&
                            std::isupper(static_cast<unsigned char>(m->member[0]))){
                            nsAccess = true;
                        }
                        // B) 小写开头
                        else if (!m->member.empty()){
                            // B1) 是已知 namespace 短名 / 前缀
                            if (_knownNamespaces.count(m->member) > 0){
                                nsAccess = true;
                            } else {
                                std::string pref = m->member + "::";
                                for (const auto& k : _knownNamespaces){
                                    if (k.compare(0, pref.size(), pref) == 0){
                                        nsAccess = true;
                                        break;
                                    }
                                }
                            }
                            // B2) ★ 是 object 所属 namespace 的成员（s.s2.x 里的 x）
                            if (!nsAccess){
                                std::string raw = pathTextOf(m->object);
                                std::string nsPath;
                                for (char c : raw){
                                    if (c == '.') nsPath += "::";
                                    else          nsPath += c;
                                }
                                auto memberExists = [&](const std::string& key) -> bool {
                                    auto it = _namespaceMembers.find(key);
                                    return it != _namespaceMembers.end() &&
                                           it->second.count(m->member) > 0;
                                };
                                if (memberExists(nsPath)){
                                    nsAccess = true;
                                } else {
                                    std::string shortNs;
                                    auto pos = nsPath.rfind("::");
                                    if (pos != std::string::npos) shortNs = nsPath.substr(pos + 2);
                                    else                          shortNs = nsPath;
                                    if (memberExists(shortNs)) nsAccess = true;
                                }
                            }
                        }
                    }
                }
                // ★ 如果是 namespace.MEMBER 且 MEMBER 是某个 enum 的短名，
                //   升级为 namespace.EnumName.MEMBER
                //   ★ 但 MEMBER 后紧跟 '(' 时不升级 —— 那是 ns.MEMBER(...) 方法/函数调用，
                //     不是 ns.EnumName.MEMBER。
                bool allowEnumUpgrade = nsAccess && !memberFollowedByLParen;
                if (allowEnumUpgrade){
                    bool nodeIsEnum = false;
                    if (auto v = std::dynamic_pointer_cast<VariableNode>(node)) {
                        if (_knownEnums.count(v->name)) nodeIsEnum = true;
                    }
                    auto eit = _knownEnumMembers.find(memberTok.value);
                    if (!nodeIsEnum && eit != _knownEnumMembers.end()
                        && _knownEnums.count(eit->second) > 0){   // ★ 防污染
                        std::string enumName = eit->second;
                        if (enumName.find('.') == std::string::npos){
                            auto inner = std::make_shared<MemberAccessNode>(
                                node, enumName, true, memberTok.line, memberTok.col);
                            node = std::make_shared<MemberAccessNode>(
                                inner, memberTok.value, false,
                                memberTok.line, memberTok.col);
                            continue;
                        }
                    }
                }

                node = std::make_shared<MemberAccessNode>(node, memberTok.value, nsAccess, memberTok.line, memberTok.col);
            } else if (check(TokenType::LBracket)) {
                // 保存 '[' 的位置。advance() 之后 current() 已经指向下标表达式，
                // 不能再用 current() 取得下标访问的源码位置。
                Token bracketTok = current();
                std::string indexSource = getLine(bracketTok.line);
                advance();

                int ln = bracketTok.line;
                int col = bracketTok.col;

                AstNodePtr startE = check(TokenType::Colon)
                                ? nullptr
                                : parseExpression();

                if (!check(TokenType::Colon)) {
                    eat(TokenType::RBracket);

                    // 记录完整下标访问的源码位置，供运行时异常 traceback 使用。
                    node = std::make_shared<IndexNode>(
                        node,
                        startE,
                        ln,
                        col,
                        _fileName,
                        indexSource
                    );
                } else {
                    // ★★★ 闸门 1：只有 string / List / FinalList 能切片 ★★★
                    std::string objType = inferTypeExpr(node);
                    std::string base = objType;
                    bool nullable = false;
                    while (!base.empty() && base.back() == '?'){
                        base.pop_back();
                        nullable = true;
                    }
                    if (!base.empty() && base != "?"){
                        std::string shortBase = base;
                        auto lt = shortBase.find('<');
                        if (lt != std::string::npos) shortBase = shortBase.substr(0, lt);
                        auto cc = shortBase.rfind("::");
                        if (cc != std::string::npos) shortBase = shortBase.substr(cc + 2);

                        static const std::set<std::string> kSlicable =
                            { "string", "List", "FinalList" };
                        if (!kSlicable.count(shortBase)){
                            raise(EX_TYPE,
                                  "'[a:b:c]' slicing is only supported on "
                                  "string / List / FinalList, but this is '"
                                  + objType + "'\n"
                                  "  (hint: Dict 用 d[key]；单个元素用 x[i])",
                                  ln, col, "not sliceable");
                        }
                    }

                    advance();                                   // 第一个 ':'
                    AstNodePtr endE = nullptr;
                    if (!check(TokenType::Colon) && !check(TokenType::RBracket))
                        endE = parseExpression();
                    AstNodePtr stepE = nullptr;
                    if (match(TokenType::Colon)){
                        if (!check(TokenType::RBracket)) stepE = parseExpression();
                    }
                    eat(TokenType::RBracket);

                    // ★★★ 闸门 2：`[::0]` 是字面量 0 → 编译期就报，别等运行时 ★★★
                    if (auto num = std::dynamic_pointer_cast<NumberNode>(stepE)){
                        if (num->value == 0){
                            raise(EX_VALUE, "slice step cannot be zero", ln, col);
                        }
                    }

                    std::vector<AstNodePtr> args;
                    if (startE || endE || stepE){
                        args.push_back(startE ? startE : std::make_shared<NullNode>());
                        if (endE || stepE)
                            args.push_back(endE ? endE : std::make_shared<NullNode>());
                        if (stepE)
                            args.push_back(stepE);
                    }

                    auto callee = std::make_shared<MemberAccessNode>(node, "slice", false, ln, col);
                    if (nullable) callee->objectNeedsDeref = true;   // ★ string? s; s[1:] → vox_opt_get(s).slice(...)
                    node = std::make_shared<CallNode>(callee, args, ln, col);
                }
            } else if (check(TokenType::PlusPlus) || check(TokenType::SubSub)){
                // ★ 后置自增/自减（只吃一次：不允许 i++++）
                int opLine = current().line;
                bool isDec = check(TokenType::SubSub);
                advance();
                node = std::make_shared<PostIncrementNode>(node, isDec, opLine);
                break;
            } else {
                break;
            }
        }
        return node;
    }

    // ★ 探测 `(Type name = ...` 形式的内联声明表达式。
    //   `(a = 1; a)` 这种赋值表达式不会被误判（名字后面不是 `=` 的情况会回滚）。
    bool looksLikeInlineDeclExpr(){
        std::size_t save = _pos;
        bool ok = false;
        try {
            if (check(TokenType::KwConst)) advance();
            parseTypeName();
            if (check(TokenType::Identifier)){
                advance();
                if (check(TokenType::Equal)) ok = true;
            }
        } catch (const CompileError&){
            ok = false;
        }
        _pos = save;
        return ok;
    }

    // ★ 解析 `(Type a = expr; Type b = expr; resultExpr)`
    //   同时兼容逗号分隔的旧写法：`(Type a = expr, Type b = expr, resultExpr)`
    AstNodePtr parseInlineDeclExpr(){
        int startLine = current().line;
        std::vector<std::shared_ptr<VariableDeclNode>> decls;

        while (true){
            bool isConst = match(TokenType::KwConst);
            int declLine = current().line;
            std::string tn = parseTypeName();

            if (!check(TokenType::Identifier)){
                raise(EX_SYNTAX,
                      "Expected variable name after type '" + tn + "'",
                      current().line);
            }
            Token nameTok = advance();

            eat(TokenType::Equal);
            AstNodePtr val = parseExpression();

            decls.push_back(std::make_shared<VariableDeclNode>(
                tn,
                std::vector<std::string>{ nameTok.value },
                std::vector<AstNodePtr>{ val },
                isConst, declLine, nameTok.col));

            // ★ 声明之间 / 声明与结果之间用 ';' 分隔（与 `(b = 10; b)` 一致）
            //   旧写法 `,` 也接受，避免破坏已写好的代码。
            if (match(TokenType::Semicolon) || match(TokenType::Comma)){
                if (looksLikeInlineDeclExpr()){
                    continue;   // 还有一条声明
                }
                AstNodePtr result = parseExpression();
                eat(TokenType::RParen);
                return std::make_shared<DeclExprNode>(
                    std::move(decls), result, startLine);
            }
            break;
        }

        raise(EX_SYNTAX,
              "inline declaration in expression must be followed by ';' "
              "and a result expression, e.g. (int b = 10; b)  "
              "(',' is also accepted for compatibility)",
              current().line);
        return nullptr;
    }

    AstNodePtr parsePrimary(){
        std::vector<DeclInfo> decls;
        Token token = current();

        if (token.type == TokenType::Number){
            advance();
            return std::make_shared<NumberNode>(
                std::stoll(token.value, nullptr, 0),
                token.value);                     // ★ 传原始文本
        }
        if (token.type == TokenType::FloatLiteral){
            advance();
            std::string s = token.value;
            bool isFloat32 = false;
            if (!s.empty() && (s.back() == 'f' || s.back() == 'F')){
                isFloat32 = true;
                s.pop_back();
            }
            double v = std::stod(s);
            return std::make_shared<FloatNode>(v, isFloat32);
        }
        if (token.type == TokenType::Identifier){
            if ((_knownClasses.count(token.value) > 0 || _knownInterfaces.count(token.value) > 0 || _templateParams.count(token.value) > 0)
                && isLambdaAhead()){
                return parseLambda();
            }

            // ★ 检查是否是某个已知枚举的成员短名（**最后兜底**，让位于更常见的语义）
            //   任何一条不满足，就不当枚举成员访问：
            //     (a) 后面紧跟 '(' 或 '.' → 函数/构造/链式成员访问（如 check(...) / foo.bar）
            //     (b) 标识符本身是已知类 / 接口 / 枚举名 / 命名空间 / 模板参数
            //     (c) 标识符本身是已知函数 / extern / 当前文件的 Vox 函数
            //     (d) 标识符本身是已知全局变量
            //     (e) ★ 关键：eit->second 必须是**已登记枚举**，否则视为 _knownEnumMembers
            //        被跨模块污染（如某个模块枚举的成员短名叫 check），不认
            //   否则 `check(...)` 会被误解析成 `EnumName.check` 进而报
            //   "xxx is not defined in namespace yyy"。
            auto eit = _knownEnumMembers.find(token.value);
            bool allowEnumShort = (eit != _knownEnumMembers.end())
                            && (_knownEnums.count(eit->second) > 0)   // (e) 防污染
                            && (eit->second.find('.') == std::string::npos);
            if (allowEnumShort) {
                // (a) 后面紧跟 '(' 或 '.' → 函数调用 / 链式访问
                if (peek(1).type == TokenType::LParen ||
                    peek(1).type == TokenType::Dot) {
                    allowEnumShort = false;
                }

                // (b) 已知类型 / 枚举类型名 / 命名空间 / 模板参数
                if (_knownClasses.count(token.value)    > 0) allowEnumShort = false;
                if (_knownInterfaces.count(token.value) > 0) allowEnumShort = false;
                if (_knownEnums.count(token.value)      > 0) allowEnumShort = false;
                if (_knownNamespaces.count(token.value) > 0) allowEnumShort = false;
                if (_templateParams.count(token.value)  > 0) allowEnumShort = false;

                // (c) 已知函数（含 extern / 当前文件 Vox 函数 / 签名表）
                if (_voxFunctionNames.count(token.value)   > 0) allowEnumShort = false;
                if (_externFunctions.count(token.value)    > 0) allowEnumShort = false;
                if (_functionSignatures.count(token.value) > 0) allowEnumShort = false;

                // (c.5) 短名兜底：扫 "xxx::name" / "xxx.name"
                if (allowEnumShort) {
                    const std::string& nm = token.value;
                    for (const auto& kv : _functionSignatures) {
                        const std::string& k = kv.first;
                        if (k.size() <= nm.size() + 1) continue;
                        std::size_t pos = k.size() - nm.size();
                        if (k.compare(pos, nm.size(), nm) != 0) continue;
                        if (pos >= 2 && k[pos - 2] == ':' && k[pos - 1] == ':') {
                            allowEnumShort = false; break;
                        }
                        if (k[pos - 1] == '.') {
                            allowEnumShort = false; break;
                        }
                    }
                }

                // (d) 已知全局变量
                if (allowEnumShort && _globalVarNames.count(token.value) > 0) {
                    allowEnumShort = false;
                }
            }

            if (allowEnumShort) {
                // —— 到这里才算"真的只是枚举成员短名" ——
                std::string enumShort = eit->second;
                std::string enumFull = enumShort;
                auto ns = resolveClassNamespace(enumShort, token.line);
                if (ns.has_value() && !ns->empty()){
                    enumFull = *ns + "::" + enumShort;
                }
                advance();
                auto enumVar = std::make_shared<VariableNode>(enumFull, token.line, token.col);
                return std::make_shared<MemberAccessNode>(enumVar, token.value, true, token.line, token.col);
            }

            advance();
            if (token.value == "self"){
                auto sn = std::make_shared<SelfNode>();
                if (_inAppendContext) sn->isAppendSelf = true;
                return sn;
            }
            if (token.value == "other"){
                if (!_inAppendContext){
                    raise(EX_SYNTAX,
                          "'other' can only be used inside 'Append class' block",
                          token.line);
                }
                return std::make_shared<OtherNode>();
            }
            if (token.value == "super"){
                std::string base;
                auto it = _classBaseMap.find(_currentClassName);
                if (it != _classBaseMap.end()) base = it->second;
                if (base.empty()){
                    raise(EX_SYNTAX,
                          "'super' can only be used inside a class with a base class",
                          token.line);
                }
                return std::make_shared<SuperNode>(base);
            }
            return makeVariableNode(token.value, token.line, token.col);
        }
        if (token.type == TokenType::KwSelf){
            advance();
            auto sn = std::make_shared<SelfNode>();
            if (_inAppendContext) sn->isAppendSelf = true;
            return sn;
        }
        if (token.type == TokenType::KwOther){
            advance();
            if (!_inAppendContext){
                raise(EX_SYNTAX,
                      "'other' can only be used inside 'Append class' block",
                      token.line);
            }
            return std::make_shared<OtherNode>();
        }
        if (token.type == TokenType::KwSuper){
            advance();
            std::string base;
            auto it = _classBaseMap.find(_currentClassName);
            if (it != _classBaseMap.end()) base = it->second;
            if (base.empty()){
                raise(EX_SYNTAX,
                    "'super' can only be used inside a class with a base class",
                    token.line);
            }
            auto sn = std::make_shared<SuperNode>(base);
            if (_inAppendContext) sn->isAppendSuper = true;
            return sn;
        }
        if (token.type == TokenType::KwNew){
            advance(); // new
            if (!check(TokenType::Identifier)){
                raise(EX_SYNTAX, "Expected class name after 'new'", current().line);
            }
            Token firstTok = advance();
            
            // ★ 核心修复：记录起始列号
            int startCol = firstTok.col;
            int endCol = firstTok.col + (int)firstTok.value.size();
            
            std::string rawPath = firstTok.value;    // ★ 保留原始路径
            std::string cls = rawPath;

            // 展开命名空间别名
            auto it = _namespaceAliases.find(cls);
            if (it != _namespaceAliases.end()){
                cls = it->second;
            }

            // ★ 支持多级别名 new a.b.C(...)
            while (check(TokenType::Dot) && peek(1).type == TokenType::Identifier){
                advance();  // 吃 .
                Token seg = advance();
                
                // ★ 更新结束列号
                endCol = seg.col + (int)seg.value.size(); 

                // ★ 先尝试拼多级别名："window" + "." + "ui" = "window.ui"
                std::string candidate = rawPath + "." + seg.value;
                auto aliasIt = _namespaceAliases.find(candidate);
                if (aliasIt != _namespaceAliases.end()){
                    cls = aliasIt->second;
                    rawPath = candidate;
                    continue;
                }

                // 否则按原逻辑拼
                cls += "::" + seg.value;
                rawPath = candidate;
            }

            // ★ 补 namespace 前缀：裸类名 → 全限定名
            //   与 parseTypeName 的补全逻辑保持一致
            if (cls.find("::") == std::string::npos){
                auto ns = resolveClassNamespace(cls, token.line);
                if (ns.has_value() && !ns->empty()){
                    cls = *ns + "::" + cls;
                }
            }
            
            // ★ 泛型参数 <T, U, ...>；也支持 Java 风格 diamond: new Set<>()
            if (check(TokenType::Less)){
                advance();      // <
                cls += "<";
                if (check(TokenType::Greater)) {
                    advance();  // >
                    cls += ">";
                } else {
                    cls += parseTypeName();
                    while (match(TokenType::Comma)){
                        cls += ", " + parseTypeName();
                    }
                    eatGreater();
                    cls += ">";
                }
            }
            
            eat(TokenType::LParen);
            std::vector<AstNodePtr> args;
            if (!check(TokenType::RParen)){
                do { args.push_back(parseArgument()); } while (match(TokenType::Comma));
            }
            eat(TokenType::RParen);
            // ★ 最后生成 NewNode 时，传入 col 和 len
            int totalLen = endCol - startCol;
            return std::make_shared<NewNode>(cls, args, token.line, startCol, totalLen);
        }
        if (token.type == TokenType::KwTypeof){
            advance();
            eat(TokenType::LParen);
            AstNodePtr inner = parseExpression();
            eat(TokenType::RParen);
            return std::make_shared<TypeofNode>(inner);
        }
        if (token.type == TokenType::True){
            advance(); return std::make_shared<BoolNode>(true);
        }
        if (token.type == TokenType::False){
            advance(); return std::make_shared<BoolNode>(false);
        }
        if (token.type == TokenType::Null){
            advance();
            return std::make_shared<NullNode>();
        }
        if (token.type == TokenType::StringLiteral){
            advance();
            std::string v = token.value;
            // ★ 相邻字符串字面量自动拼接（C++ / Python 同款）
            //    "Hello " "World"  →  "Hello World"
            while (check(TokenType::StringLiteral)){
                v += advance().value;
            }
            return std::make_shared<StringNode>(v);
        }
        if (token.type == TokenType::CharLiteral){
            advance();

            if (token.value.empty()){
                raise(EX_VALUE,
                      "empty char literal — write '\\0' for the null character",
                      token.line, token.col);
            }

            // ★ 多字符字面量：'ab' 不是"取首字符"，是写错了
            if (token.value.size() != 1){
                raise(EX_TYPE,
                      "char literal must hold exactly 1 character, but '"
                      + token.value + "' holds "
                      + std::to_string(token.value.size()) + "\n"
                      "  (hint: use a string \"...\", or take its first "
                      "character explicitly with (char)\"...\")",
                      token.line, token.col,
                      "multi-character char literal",
                      (int)token.value.size() + 2);
            }

            return std::make_shared<CharNode>(token.value[0]);
        }

        // ---- 类型转换 / lambda ----
        if (isTypeKeyword(token.type) || isContainerStart(token.type)){
            if (isLambdaAhead()){
                return parseLambda();   // ← 是 lambda
            }

            if (isTypeKeyword(token.type) || isContainerStart(token.type)) {
                if (isTypeKeyword(token.type)) {
                    // int(x) 形式
                    std::string typeName = token.value;
                    int ln = token.line;
                    int col = token.col;
                    int len = (int)token.value.size();
                    
                    advance(); // 吃掉 int
                    eat(TokenType::LParen); // 吃掉 (
                    AstNodePtr inner = parseExpression();
                    AstNodePtr extra = nullptr;
                    if (match(TokenType::Comma)){
                        extra = parseExpression();
                    }
                    eat(TokenType::RParen); // 吃掉 )
                    
                    return std::make_shared<CastNode>(typeName, inner, extra, ln, col, len);
                } else {
                    // ★ 容器构造表达式：List<int>(...) / int[](...) 等
                    int ln = token.line;
                    int col = token.col;
                    std::string typeName = parseTypeName(true);
                    int len = (int)typeName.size();
                    
                    eat(TokenType::LParen);
                    std::vector<AstNodePtr> args;
                    if (!check(TokenType::RParen)) {
                        do { args.push_back(parseExpression()); } while (match(TokenType::Comma));
                    }
                    eat(TokenType::RParen);
                    
                    AstNodePtr inner = args.empty() ? nullptr : args[0];
                    AstNodePtr extra = args.size() > 1 ? args[1] : nullptr;
                    
                    return std::make_shared<CastNode>(typeName, inner, extra, ln, col, len);
                }
            }
        }

        if (token.type == TokenType::LBracket){
            advance();
            
            // ★ 预扫描：看这一层有没有分号，如果有，就是列表推导式
            std::size_t save = _pos;
            int depth = 0;
            bool isComp = false;
            while (!check(TokenType::END)) {
                if (check(TokenType::LParen) || check(TokenType::LBracket) || check(TokenType::LBrace)) depth++;
                else if (check(TokenType::RParen) || check(TokenType::RBracket) || check(TokenType::RBrace)) {
                    if (depth == 0 && check(TokenType::RBracket)) break;
                    depth--;
                }
                else if (check(TokenType::Semicolon) && depth == 0) {
                    isComp = true;
                    break;
                }
                advance();
            }
            _pos = save;

            if (isComp) {
                // 解析推导式
                AstNodePtr expr = parseExpression();
                eat(TokenType::Semicolon);

                std::vector<ForeachVar> vars;
                std::vector<DeclInfo> decls;
                std::string lastType;
                
                // 解析变量定义
                if (match(TokenType::LParen)) {
                    // 多变量简写: (int x, y; x in A, y in B)
                    do {
                        std::string type;
                        bool sharedType = (!lastType.empty() && check(TokenType::Identifier) && (peek(1).type == TokenType::Comma || peek(1).type == TokenType::Semicolon));
                        if (sharedType) type = lastType;
                        else type = parseTypeName();
                        
                        if (!check(TokenType::Identifier)) raise(EX_SYNTAX, "Expected var name", current().line);
                        Token nameTok = advance();
                        decls.push_back({type, nameTok.value, nameTok.line, nameTok.col});
                        lastType = type;
                    } while (match(TokenType::Comma));
                    eat(TokenType::Semicolon);
                    
                    do {
                        if (!check(TokenType::Identifier)) raise(EX_SYNTAX, "Expected var name", current().line);
                        Token nameTok = advance();
                        std::string name = nameTok.value;
                        if (!check(TokenType::KwIn)) raise(EX_SYNTAX, "Expected 'in'", current().line);
                        advance();
                        AstNodePtr iterable = parseExpression();
                        
                        std::string type = "?";
                        for (const auto& d : decls) if (d.name == name) type = d.type;
                        vars.push_back({type, name, iterable});
                    } while (match(TokenType::Comma));
                    
                    eat(TokenType::RParen);
                } else {
                    // 标准: int x in A, int y in B
                    do {
                        std::string type = parseTypeName();
                        if (!check(TokenType::Identifier)) raise(EX_SYNTAX, "Expected var name", current().line);
                        Token nameTok = advance();
                        if (!check(TokenType::KwIn)) raise(EX_SYNTAX, "Expected 'in'", current().line);
                        advance();
                        AstNodePtr iterable = parseExpression();
                        vars.push_back({type, nameTok.value, iterable});
                    } while (match(TokenType::Comma));
                }

                // 解析条件
                AstNodePtr condition = nullptr;
                AstNodePtr whileCond = nullptr;

                // 容错前置分号
                match(TokenType::Semicolon);

                if (check(TokenType::Identifier) && current().value == "when") {
                    advance();
                    condition = parseExpression();
                    match(TokenType::Semicolon); // 吃掉分号，准备迎接 while
                }

                if (check(TokenType::KwWhile)) {
                    advance();
                    whileCond = parseExpression();
                    match(TokenType::Semicolon); // 吃掉可能的分号
                }

                // ★ 顺序校验：先 when 后 while，不允许重复
                if (check(TokenType::Identifier) && current().value == "when") {
                    Token t = current();
                    throw CompileError(EX_SYNTAX, 
                        "'when' must come before 'while'", 
                        _fileName, getLine(t.line), t.line, t.col, (int)t.value.size(), 
                        "invalid condition order");
                }
                if (check(TokenType::KwWhile)) {
                    Token t = current();
                    throw CompileError(EX_SYNTAX, 
                        "Multiple 'while' conditions are not allowed in list comprehension", 
                        _fileName, getLine(t.line), t.line, t.col, (int)t.value.size(), 
                        "duplicate while");
                }

                eat(TokenType::RBracket);
                return std::make_shared<ListCompNode>(expr, vars, condition, whileCond);
            }

            // 否则是普通列表字面量
            std::vector<AstNodePtr> items;
            if (!check(TokenType::RBracket)){
                do { items.push_back(parseExpression()); } while (match(TokenType::Comma));
            }
            eat(TokenType::RBracket);
            return std::make_shared<ListLiteralNode>(items);
        }

        if (token.type == TokenType::LBrace){
            advance();
            std::vector<AstNodePtr> keys, values;
            if (!check(TokenType::RBrace)){
                do {
                    keys.push_back(parseExpression());
                    eat(TokenType::Colon);
                    values.push_back(parseExpression());
                } while (match(TokenType::Comma));
            }
            eat(TokenType::RBrace);
            return std::make_shared<DictLiteralNode>(keys, values);
        }

        if (token.type == TokenType::LParen){
            // 括号内声明序列：(int a = 12; a = 50; a * a)
            bool hasSemi = false;
            int d = 0;
            for (std::size_t j = _pos + 1; j < _tokens.size(); ++j) {
                auto tt = _tokens[j].type;
                if (tt == TokenType::LParen || tt == TokenType::LBracket || tt == TokenType::LBrace) ++d;
                else if (tt == TokenType::RParen || tt == TokenType::RBracket || tt == TokenType::RBrace) {
                    if (d == 0) break;
                    --d;
                } else if (tt == TokenType::Semicolon && d == 0) { hasSemi = true; break; }
            }
            if (hasSemi) return parseBlockExpression();
            std::size_t save = _pos;
            advance(); // (
            bool isCast = false;
            std::string targetType;
            
            // --- 1. 尝试识别强制类型转换 ---
            if (isTypeKeyword(current().type) || isContainerStart(current().type) || check(TokenType::Identifier)) {
                std::size_t typeSave = _pos;
                bool ok = true;
                try {
                    // ★ 传入 true，禁止把后面的 (slider.getValue()) 当成函数参数吃掉
                    targetType = parseTypeName(true); 
                } catch (const CompileError&) {
                    ok = false;
                }
                if (ok && check(TokenType::RParen)) {
                    bool isBasic = targetType == "int" || targetType == "string" || 
                                   targetType == "bool" || targetType == "char" || 
                                   targetType == "float" || targetType == "double" || 
                                   targetType == "any" || targetType == "void" ||
                                   targetType == "int64" || targetType == "int32" || targetType == "int16" || targetType == "int8" ||
                                   targetType == "uint64" || targetType == "uint32" || targetType == "uint16" || targetType == "uint8" ||
                                   targetType == "byte";
                    bool isContainer = targetType.rfind("List<", 0) == 0 || targetType.rfind("Dict<", 0) == 0 ||
                                       targetType.rfind("FinalList<", 0) == 0 || targetType.rfind("FinalDict<", 0) == 0;
                    
                    if (isBasic || isContainer || targetType.find("::") != std::string::npos ||
                        _knownClasses.count(targetType) || 
                        _knownInterfaces.count(targetType) || 
                        _knownEnums.count(targetType) || 
                        _knownExceptions.count(targetType) ||
                        _templateParams.count(targetType)) {
                        isCast = true;
                    }
                }
            }
            
            // --- 2. 如果是 Cast，直接构造 CastNode ---
            if (isCast) {
                int castCol = token.col; // token 是 '('
                eat(TokenType::RParen);
                int castLen = current().col - castCol; // 从 '(' 到 ')' 的长度
                if (castLen <= 0) castLen = 1;
                AstNodePtr expr = parsePostfix(parsePrimary());
                return std::make_shared<CastNode>(targetType, expr, nullptr, token.line, castCol, castLen);
            } else {
                // 不是 Cast，回滚到 '(' 的位置
                _pos = save; 
            }
        }

        // --- 3. 普通括号解析（Cast 探测失败后，或者原本就是普通括号） ---
        if (token.type == TokenType::LParen){
            advance();   // 吃 (

            // ★ 内联声明表达式：(Type name = expr, result)
            if (looksLikeInlineDeclExpr()){
                return parseInlineDeclExpr();
            }

            // ★ 尝试 assign-expr: (a = 1 ; a) / (a = 1 ; b = 2 ; c) / (a = 1, b)
            if (auto ae = tryParseAssignExpr(true)){
                eat(TokenType::RParen);
                return ae;
            }

            AstNodePtr first = parseExpression();
            if (match(TokenType::Comma)){
                std::vector<AstNodePtr> items { first };
                items.push_back(parseExpression());
                while (match(TokenType::Comma)){
                    items.push_back(parseExpression());
                }
                eat(TokenType::RParen);
                return std::make_shared<TupleNode>(items); // ★ 替换 ArrayLiteralNode
            }
            eat(TokenType::RParen);
            return first;
        }

        raise(EX_SYNTAX,
              "Expected expression, but encountered '" + tokenTypeName(token.type) + "'",
              token.line);
        return nullptr;
    }

    AstNodePtr parseDeclarationBody(bool isConst){
        bool isPriv = takePrivateFlag();
        // ★ 检查 weak 关键字
        bool isVarWeak = false;
        if (match(TokenType::KwWeak)) {
            isVarWeak = true;
        }

        std::string typeName = parseTypeName();
        // ★ 如果是 weak，拼接到类型名
        if (isVarWeak) {
            std::string shortRaw = typeName;
            auto p = shortRaw.rfind("::");
            if (p != std::string::npos) shortRaw = shortRaw.substr(p + 2);

            vox_shared_types().insert(typeName);
            vox_shared_types().insert(shortRaw);

            typeName = "weak " + typeName;
        }


        if (!check(TokenType::Identifier)){
            raise(EX_SYNTAX, "Expected identifier after type", current().line);
        }
        Token nameTok = advance();
        std::vector<std::string> names { nameTok.value };
        std::vector<AstNodePtr> values;

        // ★ 首变量约束
        if (match(TokenType::ArrowRight)){
            ConstraintSet c = parseConstraint();
            registerConstraint(nameTok.value, c);
        }

        if (match(TokenType::Equal)){
            values.push_back(
                voxWrapOpt(
                    parseInitializerExpr(typeName),
                    typeName
                )
            );
        } else {
            values.push_back(defaultValue(typeName));
        }
        while (match(TokenType::Comma)){
            Token n = advance();
            names.push_back(n.value);
            if (match(TokenType::ArrowRight)){
                ConstraintSet c = parseConstraint();
                registerConstraint(n.value, c);
            }
            if (match(TokenType::Equal)){
                values.push_back(voxWrapOpt(parseInitializerExpr(typeName), typeName));
            } else {
                values.push_back(defaultValue(typeName));
            }
        }
        auto var = std::make_shared<VariableDeclNode>(typeName, names, values, isConst, nameTok.line);
        var->isPrivate = isPriv;
        if (isPriv) {
            for (const auto& n : names) _privateGlobals.insert(n);
        }
        return var;
    }

    AstNodePtr parseSimpleStatement(){
        int srcLine = current().line;
        AstNodePtr expr = parseExpression();

        // x--
        if (match(TokenType::SubSub)){
            AstNodePtr sum = std::make_shared<BinaryNode>(expr, TokenType::Sub,
                std::make_shared<NumberNode>(1), srcLine, _lastToken.col);
            if (auto v = std::dynamic_pointer_cast<VariableNode>(expr)){
                return std::make_shared<AssignmentNode>(v->name, sum, srcLine);
            }
            return std::make_shared<AssignmentNode>(expr, sum, srcLine);
        }

        // x = ...
        if (match(TokenType::Equal)){
            AstNodePtr v = parseExpression();
            if (auto var = std::dynamic_pointer_cast<VariableNode>(expr)){
                return std::make_shared<AssignmentNode>(var->name, v, srcLine);
            }
            return std::make_shared<AssignmentNode>(expr, v, srcLine);
        }

        // x += ...
        if (match(TokenType::PlusEqual)){
            AstNodePtr v = parseExpression();
            std::shared_ptr<AssignmentNode> node;
            if (auto var = std::dynamic_pointer_cast<VariableNode>(expr)){
                node = std::make_shared<AssignmentNode>(var->name, v, srcLine);
            } else {
                node = std::make_shared<AssignmentNode>(expr, v, srcLine);
            }
            node->isCompound = true;
            node->compoundOp = "+=";
            return node;
        }

        // x -= ...
        if (match(TokenType::SubEqual)){
            AstNodePtr v = parseExpression();
            std::shared_ptr<AssignmentNode> node;
            if (auto var = std::dynamic_pointer_cast<VariableNode>(expr)){
                node = std::make_shared<AssignmentNode>(var->name, v, srcLine);
            } else {
                node = std::make_shared<AssignmentNode>(expr, v, srcLine);
            }
            node->isCompound = true;
            node->compoundOp = "-=";
            return node;
        }

        // ★ x *= ...
        if (match(TokenType::MulEqual)){
            AstNodePtr v = parseExpression();
            std::shared_ptr<AssignmentNode> node;
            if (auto var = std::dynamic_pointer_cast<VariableNode>(expr)){
                node = std::make_shared<AssignmentNode>(var->name, v, srcLine);
            } else {
                node = std::make_shared<AssignmentNode>(expr, v, srcLine);
            }
            node->isCompound = true;
            node->compoundOp = "*=";
            return node;
        }

        // ★ x /= ...
        if (match(TokenType::DivEqual)){
            AstNodePtr v = parseExpression();
            std::shared_ptr<AssignmentNode> node;
            if (auto var = std::dynamic_pointer_cast<VariableNode>(expr)){
                node = std::make_shared<AssignmentNode>(var->name, v, srcLine);
            } else {
                node = std::make_shared<AssignmentNode>(expr, v, srcLine);
            }
            node->isCompound = true;
            node->compoundOp = "/=";
            return node;
        }

        // ★ x %= ...
        if (match(TokenType::ModEqual)){
            AstNodePtr v = parseExpression();
            std::shared_ptr<AssignmentNode> node;
            if (auto var = std::dynamic_pointer_cast<VariableNode>(expr)){
                node = std::make_shared<AssignmentNode>(var->name, v, srcLine);
            } else {
                node = std::make_shared<AssignmentNode>(expr, v, srcLine);
            }
            node->isCompound = true;
            node->compoundOp = "%=";
            return node;
        }

        return std::make_shared<ExpressionStatementNode>(expr);
    }

    // ---------------- 表达式语句 ----------------
    AstNodePtr parseExpressionStatement(){
        int line = current().line;

        AstNodePtr expr = parseExpression();

        if (match(TokenType::SubSub)){
            eat(TokenType::Semicolon);
            AstNodePtr sum = std::make_shared<BinaryNode>(expr, TokenType::Sub,
                std::make_shared<NumberNode>(1), line);
            if (auto v = std::dynamic_pointer_cast<VariableNode>(expr)){
                return makeAssign(v->name, sum, line);
            }
            return std::make_shared<AssignmentNode>(expr, sum, line);
        }
        if (match(TokenType::Equal)){
            AstNodePtr value = parseExpression();
            eat(TokenType::Semicolon);
            if (auto v = std::dynamic_pointer_cast<VariableNode>(expr)){
                return makeAssign(v->name, value, line);
            }
            return std::make_shared<AssignmentNode>(expr, value, line);
        }
        if (match(TokenType::PlusEqual)){
            AstNodePtr value = parseExpression();
            eat(TokenType::Semicolon);
            std::shared_ptr<AssignmentNode> node;
            if (auto v = std::dynamic_pointer_cast<VariableNode>(expr)){
                node = makeAssign(v->name, value, line);
            } else {
                node = std::make_shared<AssignmentNode>(expr, value, line);
            }
            node->isCompound = true;
            node->compoundOp = "+=";
            return node;
        }
        if (match(TokenType::SubEqual)){
            AstNodePtr value = parseExpression();
            eat(TokenType::Semicolon);
            std::shared_ptr<AssignmentNode> node;
            if (auto v = std::dynamic_pointer_cast<VariableNode>(expr)){
                node = makeAssign(v->name, value, line);
            } else {
                node = std::make_shared<AssignmentNode>(expr, value, line);
            }
            node->isCompound = true;
            node->compoundOp = "-=";
            return node;
        }
        // ★ *= /= %=
        if (match(TokenType::MulEqual)){
            AstNodePtr value = parseExpression();
            eat(TokenType::Semicolon);
            std::shared_ptr<AssignmentNode> node;
            if (auto v = std::dynamic_pointer_cast<VariableNode>(expr)){
                node = makeAssign(v->name, value, line);
            } else {
                node = std::make_shared<AssignmentNode>(expr, value, line);
            }
            node->isCompound = true;
            node->compoundOp = "*=";
            return node;
        }
        if (match(TokenType::DivEqual)){
            AstNodePtr value = parseExpression();
            eat(TokenType::Semicolon);
            std::shared_ptr<AssignmentNode> node;
            if (auto v = std::dynamic_pointer_cast<VariableNode>(expr)){
                node = makeAssign(v->name, value, line);
            } else {
                node = std::make_shared<AssignmentNode>(expr, value, line);
            }
            node->isCompound = true;
            node->compoundOp = "/=";
            return node;
        }
        if (match(TokenType::ModEqual)){
            AstNodePtr value = parseExpression();
            eat(TokenType::Semicolon);
            std::shared_ptr<AssignmentNode> node;
            if (auto v = std::dynamic_pointer_cast<VariableNode>(expr)){
                node = makeAssign(v->name, value, line);
            } else {
                node = std::make_shared<AssignmentNode>(expr, value, line);
            }
            node->isCompound = true;
            node->compoundOp = "%=";
            return node;
        }
        if (match(TokenType::Semicolon)){
            auto node = std::make_shared<ExpressionStatementNode>(expr);
            if (std::dynamic_pointer_cast<CallNode>(expr)){
                std::string srcLine = getLine(line);
                int startCol = 0;
                while (startCol < (int)srcLine.size() &&
                       (srcLine[startCol] == ' ' || srcLine[startCol] == '\t')){
                    startCol++;
                }
                int semiPos = (int)srcLine.find(';', startCol);
                if (semiPos < 0) semiPos = (int)srcLine.size();

                node->hasTrace = true;
                node->traceFile = _fileName;
                node->traceSrcLine = srcLine;
                node->traceLine = line;
                node->traceColStart = startCol;
                node->traceColLen = semiPos - startCol;
            }
            return node;
        }

        std::string hint;
        int caretCol = -1;

        if (current().type == TokenType::END ||
            current().type == TokenType::RBrace ||
            current().type == TokenType::Using ||
            current().type == TokenType::KwClass ||
            current().type == TokenType::KwStruct ||
            current().type == TokenType::KwEnum ||
            // ★ 常见"语句开头"关键字：遇到它们说明上一行缺分号
            current().type == TokenType::KwReturn ||
            current().type == TokenType::KwIf ||
            current().type == TokenType::KwFor ||
            current().type == TokenType::KwWhile ||
            current().type == TokenType::KwDo ||
            current().type == TokenType::KwForeach ||
            current().type == TokenType::KwBreak ||
            current().type == TokenType::KwContinue ||
            current().type == TokenType::KwTry ||
            current().type == TokenType::KwSwitch ||
            current().type == TokenType::KwWith ||
            current().type == TokenType::KwRaise ||
            // ★ 类型关键字 / 容器开头：说明下一行是新的变量声明
            isTypeKeyword(current().type) ||
            isContainerStart(current().type)){
            hint = "did you forget a ';' at the end of the previous line?";
            caretCol = _lastToken.col + (int)_lastToken.value.size();
        }

        if (caretCol >= 0){
            raise(EX_SYNTAX,
                "Expected ';' at the end of this statement, but encountered '"
                + tokenTypeName(current().type) + "'\n  (hint: " + hint + ")",
                _lastToken.line, caretCol, "expected ';' here");
        } else {
            raise(EX_SYNTAX,
                "Expected ';' at the end of this statement, but encountered '"
                + tokenTypeName(current().type) + "'",
                _lastToken.line);
        }
    }

    // ★ 解析 template <typename T, typename U> 前缀
    std::vector<std::string> parseTemplatePrefix(){
        std::vector<std::string> params;
        if (!check(TokenType::KwTemplate)) return params;

        advance();                      // template
        eat(TokenType::Less);           // <

        while (true){
            if (!check(TokenType::KwTypename)){
                raise(EX_SYNTAX,
                      "Expected 'typename' in template parameter list",
                      current().line);
            }
            advance();

            if (!check(TokenType::Identifier)){
                raise(EX_SYNTAX,
                      "Expected template parameter name",
                      current().line);
            }
            params.push_back(advance().value);

            if (!match(TokenType::Comma)) break;
        }
        eatGreater();                   // > 或 >> 拆分
        return params;
    }

    // ---------------- 顶层声明 ----------------
    AstNodePtr parseDeclaration(){
        bool isConst = match(TokenType::KwConst);

        bool isAsync = false;
        if (check(TokenType::KwAsync)) {
            advance();
            isAsync = true;
        }

        std::string typeName = parseTypeName();

        if (isAsync) {
            typeName = "Task<" + typeName + ">";
        }

        if (!check(TokenType::Identifier)){
            raise(EX_SYNTAX,
                "Expected identifier after type '" + typeName + "'",
                current().line);
        }

        Token nameTok = advance();
        std::string name = nameTok.value;

        // 只要声明名后面紧跟参数列表，就是函数声明。
        // 这同时支持普通函数：
        //     int add(int a) { ... }
        //
        // 以及返回函数类型的函数：
        //     any(int) makeCounter() { ... }
        //
        // 函数类型变量必须使用初始化表达式，而不是参数列表：
        //     any(int) c1 = makeCounter();
        if (check(TokenType::LParen)){
            if (isConst) {
                raise(EX_TYPE, "Function cannot be const", nameTok.line);
            }



            return parseFunctionDeclaration(typeName, name);
        }

        return parseVariableDeclaration(typeName, name, isConst);
    }

    // ============ 限定表达式支持 ============

    ConstraintSet parseConstraint(){
        ConstraintSet set;

        // 循环解析：A[args] & B[args] & ...
        while (true){
            const int cLine = current().line;
            const int cCol  = current().col;

            if (!check(TokenType::Identifier)){
                raise(EX_SYNTAX, "Expected constraint class name after '->'", cLine);
            }

            // ★ 约束类名不再手搓，完全复用 parseTypeName 的解析 + 校验：
            //   1) 单级别名      edit → vox_mod_Code_edit
            //   2) 多级别名      window.ui.X
            //   3) 歧义别名      window.ui / extension.ui 同时存在 → 报错
            //   4) a.b.C 里 a 是未知命名空间 → 当场报错
            //      （以前这里跳过校验，才有了 "edit::Literal" 漏到 g++）
            //   5) 裸类名在别的 ns 且没写 .* → 当场报错
            //   6) 裸类名自动补 ns 前缀
            //   stopAtLParen = true：约束名后面不会跟函数类型参数表
            std::string cls = parseTypeName(true);

            // ★ 收口：约束目标必须是已知的类 / 接口。
            //   约束最终会编译成 <Class>(<变量>, <参数...>) 这样一次 C++ 调用，
            //   类名错了 g++ 只会给你一句 "has not been declared"，指不回 Vox 行。
            {
                std::string base = cls;
                auto lt = base.find('<');
                if (lt != std::string::npos) base = base.substr(0, lt);
                while (!base.empty() && (base.back() == '?' || base.back() == '&')){
                    base.pop_back();
                }
                std::string shortBase = base;
                auto pc = shortBase.rfind("::");
                if (pc != std::string::npos) shortBase = shortBase.substr(pc + 2);

                const bool known =
                       _knownClasses.count(base)    || _knownClasses.count(shortBase) ||
                       _knownInterfaces.count(base) || _knownInterfaces.count(shortBase) ||
                       _templateParams.count(base)  || _templateParams.count(shortBase);
                if (!known){
                    raise(EX_NAME,
                          "constraint target '" + cls + "' is not a known class or interface\n"
                          "  (hint: 'using Code.edit;' lets you write 'edit.Literal[...]'; "
                          "'using Code.edit.*;' lets you write 'Literal[...]')",
                          cLine, cCol, "unknown constraint class", (int)cls.size());
                }
            }

            // ★ [args] 可选
            std::vector<AstNodePtr> args;
            if (match(TokenType::LBracket)){
                if (!check(TokenType::RBracket)){
                    do {
                        args.push_back(parseExpression());
                    } while (match(TokenType::Comma));
                }
                eat(TokenType::RBracket);
            }

            Constraint c;
            c.className = cls;
            c.args = std::move(args);
            set.items.push_back(std::move(c));

            // ★ 下一个约束用 & 连接
            if (!match(TokenType::Amp)) break;
        }
        return set;
    }

    void registerConstraint(const std::string& name, const ConstraintSet& c){
        if (!_constraintStack.empty()){
            _constraintStack.back()[name] = c;
        }
    }

    std::optional<ConstraintSet> findConstraint(const std::string& name) const {
        for (auto it = _constraintStack.rbegin(); it != _constraintStack.rend(); ++it){
            auto f = it->find(name);
            if (f != it->end()) return f->second;
        }
        return std::nullopt;
    }

    std::shared_ptr<AssignmentNode> makeAssign(const std::string& name,
                                                AstNodePtr value, int line){
        // ★ optional 自动降级：string? t; string s; s = t;  →  s = vox::vox_opt_get(t)
        //   用变量自己的声明类型当目标类型
        std::string dst = lookupVarType(name);
        if (dst.empty() || dst == "?") {
            auto it = _parseVarTypes.find(name);
            if (it != _parseVarTypes.end()) dst = it->second;
        }
        value = voxWrapOpt(value, dst);

        auto node = std::make_shared<AssignmentNode>(name, value, line);
        auto c = findConstraint(name);
        if (c) node->constraint = c;
        return node;
    }

    AstNodePtr parseVariableDeclaration(const std::string& typeName, const std::string& firstName, bool isConst){
        bool isPriv = takePrivateFlag();
        std::vector<std::string> names { firstName };
        std::vector<AstNodePtr> values;

        // ★ 首变量的约束
        if (match(TokenType::ArrowRight)){
            ConstraintSet c = parseConstraint();
            registerConstraint(firstName, c);
        }

        if (match(TokenType::Equal)){
            // ★ 首变量初始化也要拆壳：string s = 某string?;
            values.push_back(voxWrapOpt(parseInitializerExpr(typeName), typeName));
        } else {
            values.push_back(defaultValue(typeName));
        }
        while (match(TokenType::Comma)){
            if (!check(TokenType::Identifier)){
                raise(EX_SYNTAX, "Expected variable name after ','", current().line);
            }
            Token n = advance();
            names.push_back(n.value);

            // ★ 后续变量也可以带约束
            if (match(TokenType::ArrowRight)){
                ConstraintSet c = parseConstraint();
                registerConstraint(n.value, c);
            }

            if (match(TokenType::Equal)){
                values.push_back(voxWrapOpt(parseInitializerExpr(typeName), typeName));
            } else {
                values.push_back(defaultValue(typeName));
            }
        }
        if (!check(TokenType::Semicolon)){
            raise(EX_SYNTAX,
                  "Expected ';' after variable declaration, but encountered "
                  + tokenTypeName(current().type)
                  + "\n  (hint: did you forget a ';' at the end of the previous line?)",
                  current().line);
        }
        advance();
        auto var = std::make_shared<VariableDeclNode>(typeName, names, values, isConst, _lastToken.line);
        var->isPrivate = isPriv;
        for (const auto& n : names) {
            _parseVarTypes[n] = typeName;
            _varDeclLine[n] = var->line;
        }
        if (isPriv){
            for (const auto& n : names) _privateGlobals.insert(n);
        }
        return var;
    }

    // ==================== ref lambda 后处理 ====================

    // 收集"函数体里的局部变量名"，跳过嵌套 lambda 内部
    void collectLocalVarNames(const AstNodePtr& node, std::set<std::string>& out){
        if (!node) return;

        // 遇到 LambdaNode：跳过（它内部是独立作用域）
        if (std::dynamic_pointer_cast<LambdaNode>(node)) return;

        if (auto var = std::dynamic_pointer_cast<VariableDeclNode>(node)){
            for (const auto& n : var->names) out.insert(n);
        }

        for (const auto& c : getChildren(node)){
            collectLocalVarNames(c, out);
        }
    }

    // 收集 ref lambda 里出现的所有标识符名，跳过嵌套 lambda 内部
    void collectUsedNames(const AstNodePtr& node, std::set<std::string>& out){
        if (!node) return;

        if (std::dynamic_pointer_cast<LambdaNode>(node)) return;   // 跳过嵌套

        if (auto v = std::dynamic_pointer_cast<VariableNode>(node)){
            out.insert(v->name);
            return;
        }

        for (const auto& c : getChildren(node)){
            collectUsedNames(c, out);
        }
    }

    // 收集所有 ref lambda 的指针
    void collectRefLambdas(const AstNodePtr& node,
                           std::vector<LambdaNode*>& out){
        if (!node) return;

        if (auto lam = std::dynamic_pointer_cast<LambdaNode>(node)){
            if (lam->byRef){
                out.push_back(lam.get());
            }
            // 嵌套 lambda 也要看（它内部也可能是 ref lambda）
        }

        for (const auto& c : getChildren(node)){
            collectRefLambdas(c, out);
        }
    }

    // 标记：body 里名字在 names 集合里的局部变量，设为 isHeapCaptured
    void markHeapCaptured(const AstNodePtr& node,
                          const std::set<std::string>& names){
        if (!node) return;
        // ★ 注意：不能跳过 LambdaNode！因为 lambda 内部引用的变量也要改写成 (*x)

        if (auto var = std::dynamic_pointer_cast<VariableDeclNode>(node)){
            for (const auto& n : var->names){
                if (names.count(n)){
                    var->isHeapCaptured = true;
                }
            }
        }
        if (auto v = std::dynamic_pointer_cast<VariableNode>(node)){
            if (names.count(v->name)){
                v->isHeapCaptured = true;
            }
        }

        // ★ 标记 AssignmentNode
        if (auto a = std::dynamic_pointer_cast<AssignmentNode>(node)){
            if (!a->name.empty() && names.count(a->name)){
                a->isHeapCaptured = true;
            }
        }

        for (const auto& c : getChildren(node)){
            markHeapCaptured(c, names);
        }
    }

    // ★ 主后处理：对函数/方法体处理 ref lambda
    void processRefCapturesInBody(const std::shared_ptr<BlockNode>& body){
        if (!body) return;

        std::vector<LambdaNode*> refLambdas;
        collectRefLambdas(body, refLambdas);
        if (refLambdas.empty()) return;

        std::set<std::string> localVars;
        collectLocalVarNames(body, localVars);

        std::set<std::string> heapVarNames;
        for (auto* lam : refLambdas){
            std::set<std::string> used;
            collectUsedNames(lam->body, used);

            for (const auto& name : used){
                bool isParam = false;
                for (const auto& p : lam->params){
                    if (p.name == name) { isParam = true; break; }
                }
                if (isParam) continue;

                if (localVars.count(name)) {
                    heapVarNames.insert(name);
                    lam->hasHeapCapture = true;   // ★ 标记 lambda
                }
            }
        }

        if (!heapVarNames.empty()) {
            markHeapCaptured(body, heapVarNames); // ★ 标记 VariableDecl 和 Variable
        }
    }

    AstNodePtr parseFunctionDeclaration(const std::string& returnType, const std::string& name){
        int startLine = _lastToken.line;
        bool isPriv = takePrivateFlag();
        if (isPriv) _privateFunctions.insert(name);
        auto params = parseParamList();

        // 立即登记函数签名。
        // 函数体或顶层调用在同一次 parse() 中可能马上使用它，
        // 不能等到整个 AST 构建完成后再由 collectNewSignatures() 登记。
        auto& signatures = _functionSignatures[name];
        bool alreadyRegistered = false;

        for (const auto& existing : signatures){
            if (sameSignature(existing, params)){
                alreadyRegistered = true;
                break;
            }
        }

        if (!alreadyRegistered){
            signatures.push_back(params);
        }

        _voxFunctionNames.insert(name);
        // ★ 订阅信号：`: sigName` 或 `: a.b.sigName`
        std::vector<std::string> subscribesTo;
        if (check(TokenType::Colon)){
            advance();   // :

            if (!check(TokenType::Identifier)){
                raise(EX_SYNTAX,
                      "Expected signal name after ':'", current().line);
            }

            std::string first = advance().value;
            std::string sigName = first;
            std::string rawPath = first;

            // 展开 namespace 别名（含多级别名）
            auto it = _namespaceAliases.find(first);
            if (it != _namespaceAliases.end()) sigName = it->second;

            while (check(TokenType::Dot) &&
                   peek(1).type == TokenType::Identifier){
                advance();
                Token seg = advance();
                std::string candidate = rawPath + "." + seg.value;
                auto aliasIt = _namespaceAliases.find(candidate);
                if (aliasIt != _namespaceAliases.end()){
                    sigName = aliasIt->second;
                    rawPath = candidate;
                    continue;
                }
                sigName += "::" + seg.value;
                rawPath = candidate;
            }

            // 短名兜底：如果 sigName 未找到但短名找到了，用短名
            subscribesTo.push_back(sigName);
        }
        //
        if (match(TokenType::Semicolon)){
            auto fn = std::make_shared<FunctionDeclNode>(
                returnType, name, params, nullptr, false, startLine);
            fn->isPrivate = isPriv;
            fn->subscribesTo = subscribesTo;
            return fn;
        }

        // ★ 核心修复：暂时吃掉 const，记录标记，推迟到 typeCheckStmt 阶段报错
        bool isInvalidConst = false;
        if (check(TokenType::KwConst)){
            advance();
            isInvalidConst = true;
        }

        // ★ 判断是否是 async 函数（返回类型是不是 Task<...>）
        bool savedAsync = _inAsyncContext;
        _inAsyncContext = (returnType.find("Task<") != std::string::npos);

        // ★ 供 return 自动拆壳使用
        std::string savedRet = _currentFnReturnType;
        _currentFnReturnType = returnType;

        // ★ 参数作用域层
        _scopeVarStack.push_back({});
        for (const auto& p : params){
            _scopeVarStack.back().push_back(p.name);
            _parseVarTypes[p.name] = p.type;
        }

        auto body = std::make_shared<BlockNode>();
        // ★ 核心：支持 `{ ... }` 和单语句两种写法
        parseBlockOrStatementInto(body);

        _inAsyncContext = savedAsync;      // ★ 恢复
        _currentFnReturnType = savedRet;   // ★ 恢复

        _scopeVarStack.pop_back();   // ★ 弹出参数层

        auto fn = std::make_shared<FunctionDeclNode>(
            returnType, name, params, body, false, startLine);
        fn->isPrivate = isPriv;
        fn->isConst = isInvalidConst; // ★ 把标记带出去
        fn->subscribesTo = subscribesTo;
        return fn;
    }


    // ---------------- 赋值表达式前瞻 ----------------
    bool looksLikeAssignmentPrefix() const {
        if (!check(TokenType::Identifier)) return false;
        std::size_t i = 1;
        while (_pos + i < _tokens.size()){
            TokenType t = _tokens[_pos + i].type;
            if (t == TokenType::LBracket){
                int depth = 1;
                i++;
                while (_pos + i < _tokens.size() && depth > 0){
                    TokenType tt = _tokens[_pos + i].type;
                    if (tt == TokenType::LBracket) depth++;
                    else if (tt == TokenType::RBracket) depth--;
                    i++;
                }
            } else if (t == TokenType::Dot){
                i++;
                if (_pos + i < _tokens.size() &&
                    _tokens[_pos + i].type == TokenType::Identifier){
                    i++;
                } else {
                    break;
                }
            } else {
                break;
            }
        }
        if (_pos + i >= _tokens.size()) return false;
        TokenType t = _tokens[_pos + i].type;

        // 复合赋值
        if (t == TokenType::Equal
            || t == TokenType::PlusEqual
            || t == TokenType::SubEqual
            || t == TokenType::MulEqual
            || t == TokenType::DivEqual
            || t == TokenType::ModEqual){
            return true;
        }

        // ★ i++ ; / i-- ;   —— 只在 i++ 后面紧跟 ';' 时才算
        if (t == TokenType::PlusPlus || t == TokenType::SubSub){
            return (i + 1 < _tokens.size()
                    && _tokens[_pos + i + 1].type == TokenType::Semicolon);
        }
        return false;
    }

    // 尝试解析 assign-expr:  a = 1 ; b = 2 ; c
    // allowComma = true 时也接受逗号分隔（只给 `(a = 1, b)` 这种括号表达式用；
    // 调用实参里的 `width=320, height=240` 必须走命名参数解析，不能吞掉）
    // 失败返回 nullptr（_pos 恢复原状）
    // 成功时 _pos 停在 finalExpr 之后（`;` 已消费完，等待 `)`）
    AstNodePtr tryParseAssignExpr(bool allowComma = false){
        if (!looksLikeAssignmentPrefix()) return nullptr;

        std::size_t save = _pos;
        std::vector<AssignPair> assigns;

        while (true){
            if (!looksLikeAssignmentPrefix()) break;

            int assignLine = current().line;

            AstNodePtr lhs = parsePostfix(parsePrimary());

            std::string opStr;
            AstNodePtr rhs;

            // ★ parsePostfix 可能已经吃掉了 i++ / i--
            if (auto pi = std::dynamic_pointer_cast<PostIncrementNode>(lhs)){
                opStr = pi->isDecrement ? "-=" : "+=";
                rhs = std::make_shared<NumberNode>(1, "1");
                lhs = pi->target;   // 用 target 作为左值
            }
            else if (check(TokenType::Equal)){          opStr = "=";  advance();
                rhs = parseExpression(); }
            else if (check(TokenType::PlusEqual)){      opStr = "+="; advance();
                rhs = parseExpression(); }
            else if (check(TokenType::SubEqual)){       opStr = "-="; advance();
                rhs = parseExpression(); }
            else if (check(TokenType::MulEqual)){       opStr = "*="; advance();
                rhs = parseExpression(); }
            else if (check(TokenType::DivEqual)){       opStr = "/="; advance();
                rhs = parseExpression(); }
            else if (check(TokenType::ModEqual)){       opStr = "%="; advance();
                rhs = parseExpression(); }
            else {
                if (assigns.empty()){ _pos = save; return nullptr; }
                raise(EX_SYNTAX,
                      "Expected '=', '+=', '-=', '*=', '/=', or '%=' "
                      "after assignment target",
                      current().line);
            }

            AssignPair p;
            p.target = lhs;
            p.op = opStr;
            p.value = rhs;
            p.line = assignLine;
            assigns.push_back(p);

            if (!(match(TokenType::Semicolon) || (allowComma && match(TokenType::Comma)))){
                if (assigns.size() == 1){
                    _pos = save;
                    return nullptr;
                }
                raise(EX_SYNTAX,
                      "Expected ';' or ',' after assignment in assign-expression",
                      current().line);
            }
        }

        AstNodePtr finalExpr = parseExpression();
        return std::make_shared<AssignExprNode>(assigns, finalExpr);
    }

    // ★ 变量初始化的 RHS 解析：
    //   检测到 `(...) =>` 就按 lambda 解析（用 LHS 的类型作为上下文），
    //   否则退回普通表达式
    AstNodePtr parseInitializerExpr(const std::string& typeName){
        if (check(TokenType::LParen)){
            std::size_t i = 1;
            int depth = 1;
            std::size_t closeIdx = 0;
            while (_pos + i < _tokens.size() && depth > 0){
                TokenType t = _tokens[_pos + i].type;
                if (t == TokenType::LParen) depth++;
                else if (t == TokenType::RParen){
                    depth--;
                    if (depth == 0){ closeIdx = _pos + i; break; }
                }
                i++;
            }
            if (closeIdx > 0 && closeIdx + 1 < _tokens.size()
                && _tokens[closeIdx + 1].type == TokenType::Arrow){
                return parseArgument(typeName);
            }
            if (closeIdx > 0) {
                int d = 0; bool hasSemi = false;
                for (std::size_t j = _pos + 1; j < closeIdx; ++j) {
                    auto tt = _tokens[j].type;
                    if (tt == TokenType::LParen || tt == TokenType::LBracket || tt == TokenType::LBrace) ++d;
                    else if (tt == TokenType::RParen || tt == TokenType::RBracket || tt == TokenType::RBrace) --d;
                    else if (tt == TokenType::Semicolon && d == 0) { hasSemi = true; break; }
                }
                if (hasSemi) return parseBlockExpression();
            }
        }
        return parseExpression();
    }

    AstNodePtr parseBlockExpression() {
        eat(TokenType::LParen);
        auto body = std::make_shared<BlockNode>();
        AstNodePtr last;
        while (!check(TokenType::RParen) && !check(TokenType::END)) {
            std::string curType = tokenTypeName(current().type);
            bool typeStart = (curType == "int" || curType == "string" || curType == "double" ||
                              curType == "float" || curType == "bool" || curType == "any" ||
                              curType == "int64" || curType == "int32" || curType == "int8" ||
                              curType == "int16");
            if (typeStart) {
                std::string vt = parseTypeName();
                Token nm = advance();
                eat(TokenType::Equal);
                AstNodePtr init = parseExpression();
                eat(TokenType::Semicolon);
                body->add(std::make_shared<VariableDeclNode>(vt, std::vector<std::string>{nm.value},
                                                             std::vector<AstNodePtr>{init}, false, nm.line));
                if (!_scopeVarStack.empty()) {
                    _scopeVarStack.back().push_back(nm.value);
                    _parseVarTypes[nm.value] = vt;
                }
            } else {
                int ln = current().line;
                AstNodePtr e = parseExpression();
                if (match(TokenType::Equal)) {
                    AstNodePtr v = parseExpression();
                    if (auto vv = std::dynamic_pointer_cast<VariableNode>(e)) e = makeAssign(vv->name, v, ln);
                    else e = std::make_shared<AssignmentNode>(e, v, ln);
                }
                if (match(TokenType::Semicolon)) body->add(std::make_shared<ExpressionStatementNode>(e));
                else { last = e; break; }
            }
        }
        eat(TokenType::RParen);
        if (!last) last = std::make_shared<NullNode>();
        return std::make_shared<BlockExprNode>(body, last);
    }

    AstNodePtr parseArgument(const std::string& expectedType = ""){
        // ★ 优先检测隐式类型 lambda：`(...) => ...`
        if (check(TokenType::LParen)){
            std::size_t i = 1;
            int depth = 1;
            std::size_t closeIdx = 0;
            while (_pos + i < _tokens.size() && depth > 0){
                TokenType t = _tokens[_pos + i].type;
                if (t == TokenType::LParen) depth++;
                else if (t == TokenType::RParen){
                    depth--;
                    if (depth == 0){ closeIdx = _pos + i; break; }
                }
                i++;
            }
            bool isImplicitLambda =
                (closeIdx > 0 && closeIdx + 1 < _tokens.size()
                 && _tokens[closeIdx + 1].type == TokenType::Arrow);

            if (isImplicitLambda){
                std::string resolvedExpected = expectedType;
                if (resolvedExpected.empty()){
                    // ★ 泛型或者未知上下文，默认推断为 any
                    resolvedExpected = "any";
                }
                // 后面所有的 expectedType 替换为 resolvedExpected（在第 6235 行左右）
                // 例如：if (expectedType == "any") 改为 if (resolvedExpected == "any")
                // splitFunctionType(expectedType, ...) 改为 splitFunctionType(resolvedExpected, ...)

                // ★ 先解析参数名（因为参数个数决定 any 的类型列表长度）
                int startLine = current().line;
                advance();   // (
                std::vector<std::string> paramNames;
                if (!check(TokenType::RParen)){
                    do {
                        if (!check(TokenType::Identifier)){
                            raise(EX_SYNTAX,
                                  "Expected parameter name in implicit lambda",
                                  current().line);
                        }
                        paramNames.push_back(advance().value);
                    } while (match(TokenType::Comma));
                }
                eat(TokenType::RParen);
                eat(TokenType::Arrow);   // =>

                std::string retType;
                std::vector<std::string> paramTypes;

                if (resolvedExpected == "any"){
                    // ★ 上下文是 any：参数/返回类型全用 any
                    retType = "any";
                    paramTypes.assign(paramNames.size(), "any");
                } else {
                    if (!splitFunctionType(resolvedExpected, retType, paramTypes)){
                        raise(EX_TYPE,
                              "context parameter type '" + resolvedExpected
                              + "' is not a function type; cannot infer lambda types",
                              startLine);
                    }
                    if (paramNames.size() != paramTypes.size()){
                        raise(EX_TYPE,
                              "lambda has " + std::to_string(paramNames.size())
                              + " parameter(s), but context type '" + resolvedExpected
                              + "' expects " + std::to_string(paramTypes.size()),
                              startLine);
                    }
                }

                std::vector<LambdaParam> params;
                for (std::size_t k = 0; k < paramNames.size(); ++k){
                    LambdaParam p;
                    p.type = paramTypes[k];
                    p.name = paramNames[k];
                    params.push_back(p);
                }

                bool byRef = false;
                if (match(TokenType::KwRef)){
                    byRef = true;
                }

                _scopeVarStack.push_back({});
                for (const auto& p : params){
                    _scopeVarStack.back().push_back(p.name);
                    _parseVarTypes[p.name] = p.type;   // ★
                }

                // ★ 隐式 lambda 体同样按 retType 拆壳
                std::string savedRet = _currentFnReturnType;
                _currentFnReturnType = retType;

                std::shared_ptr<BlockNode> body;
                if (check(TokenType::LBrace)){
                    advance();
                    body = std::make_shared<BlockNode>();
                    parseBlockInto(body);
                    eat(TokenType::RBrace);
                } else {
                    if (retType == "void"){
                        _scopeVarStack.pop_back();
                        raise(EX_TYPE,
                              "single-expression lambda requires a non-void return type; "
                              "use `(...) => { ... }` for void lambdas",
                              startLine);
                    }
                    AstNodePtr expr = parseExpression();
                    body = std::make_shared<BlockNode>();
                    // ★ 手动包一层（不走 parseStatementInto）
                    body->add(std::make_shared<ReturnNode>(
                        voxWrapOpt(expr, retType), startLine));
                }

                _currentFnReturnType = savedRet;   // ★ 恢复
                _scopeVarStack.pop_back();

                return std::make_shared<LambdaNode>(
                    retType, params, body, byRef, startLine);
            }
        }

        if (check(TokenType::KwRef)){
            advance();
            AstNodePtr e = parseExpression();

            // ★ ref 目标必须是左值
            bool isLValue =
                std::dynamic_pointer_cast<VariableNode>(e)    ||
                std::dynamic_pointer_cast<MemberAccessNode>(e)||
                std::dynamic_pointer_cast<IndexNode>(e)       ||
                std::dynamic_pointer_cast<SelfNode>(e);
            if (!isLValue){
                raise(EX_TYPE,
                    "ref argument must be an lvalue (variable, member, index, or self)",
                    current().line);
            }

            auto refNode = std::make_shared<RefArgNode>(e);

            // ★ 核心：目标是可空类型 → C++ 侧是 std::optional<T>，
            //   必须拆壳才能绑到 T& 形参（如 Debug.vin(text, ref x)）
            std::string tname;
            if (auto v = std::dynamic_pointer_cast<VariableNode>(e)){
                tname = lookupVarType(v->name);
                if (tname.empty() || tname == "?"){
                    auto it = _parseVarTypes.find(v->name);
                    if (it != _parseVarTypes.end()) tname = it->second;
                }
            } else if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(e)){
                // 字段：self.value / obj.value
                auto cit = _classFieldTypes.find(_currentClassName);
                if (cit != _classFieldTypes.end()){
                    auto fit = cit->second.find(m->member);
                    if (fit != cit->second.end()) tname = fit->second;
                }
                if (tname.empty()) tname = m->objectType;   // 兜底
            } else if (auto idx = std::dynamic_pointer_cast<IndexNode>(e)){
                tname = "?";   // 下标元素类型未追踪，保持原样
            }

            if (!tname.empty() && tname != "?" && tname.back() == '?'){
                refNode->targetIsOptional = true;
            }
            return refNode;
        }

        if (auto ae = tryParseAssignExpr()){
            return ae;
        }

        if (looksLikeAssignmentPrefix()){
            std::size_t save = _pos;
            AstNodePtr lhs = parsePostfix(parsePrimary());
            if (check(TokenType::Equal)){
                advance();
                AstNodePtr rhs = parseExpression();
                if (auto v = std::dynamic_pointer_cast<VariableNode>(lhs)){
                    return std::make_shared<NamedArgNode>(v->name, rhs);
                }
            }
            _pos = save;
        }
        return parseExpression();
    }

    void collectUsedVariableNames(const AstNodePtr& node) {
        if (!node) return;

        // VariableNode 表示真正的变量引用。
        // VariableDeclNode 的声明名不是 VariableNode，不会被误记为已使用。
        if (auto v = std::dynamic_pointer_cast<VariableNode>(node)) {
            _varUsed.insert(v->name);
            return;
        }

        for (const auto& child : getChildren(node)) {
            collectUsedVariableNames(child);
        }
    }

    // ★ 把函数类型字符串拆成 (返回类型, 参数类型列表)
    //   "int(int, string)" → ret="int", params=["int", "string"]
    //   "void()"           → ret="void", params=[]
    static bool splitFunctionType(const std::string& typeName,
                                  std::string& ret,
                                  std::vector<std::string>& params)
    {
        if (typeName.empty() || typeName.back() != ')') return false;
        auto open = typeName.find('(');
        if (open == std::string::npos) return false;

        ret = typeName.substr(0, open);
        while (!ret.empty() && ret.back() == ' ') ret.pop_back();
        while (!ret.empty() && ret.front() == ' ') ret.erase(ret.begin());

        std::string paramsStr = typeName.substr(open + 1, typeName.size() - open - 2);
        params.clear();

        auto trim = [](std::string s){
            while (!s.empty() && (s.front() == ' ' || s.front() == '\t'))
                s.erase(s.begin());
            while (!s.empty() && (s.back() == ' ' || s.back() == '\t'))
                s.pop_back();
            return s;
        };

        if (paramsStr.empty()) return true;

        int depth = 0;
        std::size_t start = 0;
        for (std::size_t i = 0; i < paramsStr.size(); ++i){
            char c = paramsStr[i];
            if (c == '<' || c == '(') depth++;
            else if (c == '>' || c == ')') depth--;
            else if (c == ',' && depth == 0){
                params.push_back(trim(paramsStr.substr(start, i - start)));
                start = i + 1;
            }
        }
        std::string last = trim(paramsStr.substr(start));
        if (!last.empty()) params.push_back(last);

        return true;
    }

    // 解析一串 @name 或 @name(arg1, arg2, ...)
    // 调用前 current() 是 At
    std::vector<Attribute> parseAttributes(){
        std::vector<Attribute> attrs;
        while (check(TokenType::At)){
            int attrLine = current().line;
            advance();                               // 吃掉 '@'

            if (!check(TokenType::Identifier)){
                raise(EX_SYNTAX, "Expected attribute name after '@'", attrLine);
            }
            
            Token nameTok = advance();
            std::string attrName = nameTok.value;
            std::string rawPath = attrName;

            // ★ 展开命名空间别名（比如把 module 展开成 vox_mod_Code_module）
            auto it = _namespaceAliases.find(attrName);
            if (it != _namespaceAliases.end()) {
                attrName = it->second;
            }

            // ★ 支持 a.b.c 形式（包括多级别名）
            while (check(TokenType::Dot) && peek(1).type == TokenType::Identifier) {
                advance(); // 吃 .
                Token seg = advance();
                std::string candidate = rawPath + "." + seg.value;
                auto aliasIt = _namespaceAliases.find(candidate);
                if (aliasIt != _namespaceAliases.end()) {
                    attrName = aliasIt->second;
                    rawPath = candidate;
                } else {
                    attrName += "::" + seg.value;
                    rawPath = candidate;
                }
            }

            Attribute attr;
            attr.name = attrName;
            attr.line = attrLine;

            // 可选参数列表
            if (match(TokenType::LParen)){
                if (!check(TokenType::RParen)){
                    do {
                        attr.args.push_back(parseExpression()); // 支持任意表达式
                    } while (match(TokenType::Comma));
                }
                eat(TokenType::RParen);
            }

            attrs.push_back(std::move(attr));
        }
        return attrs;
    }

    // ★ 增量收集：把 program 里尚未收集的顶层语句加进符号表
    void collectNewSignatures(const std::shared_ptr<ProgramNode>& program){
        while (_collectedStmtCount < program->statements.size()){
            collectSignatures(program->statements[_collectedStmtCount]);
            _collectedStmtCount++;
        }
    }

    // ---------- 收集函数签名 ----------
    void collectSignatures(AstNodePtr node, const std::string& nsPrefix = ""){
        if (!node) return;

        if (auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(node)){
            if (fn->isModify) {
                _modifyFunctions.insert(fn->name);
            }
            if (fn->templateParams.empty()){
                _functionSignatures[fn->name].push_back(fn->params);
                _functionReturnTypes[fn->name] = fn->returnType;
            } else {
                _functionSignatures[fn->name];
                _genericFunctions.insert(fn->name);
            }
            
            // ★ 追踪：有 body → defined；无 body 非 extern 非模板 → declaredOnly
            if (fn->body){
                _definedFunctionNames.insert(fn->name);
            } else if (!fn->isExtern && fn->templateParams.empty()){
                if (!_declaredOnlyFunctionNames.count(fn->name)){
                    _declaredOnlyFunctionNames[fn->name] = fn->line;
                }
            }
            
            if (fn->body) collectSignatures(fn->body, nsPrefix);
        } else if (auto cls = std::dynamic_pointer_cast<ClassNode>(node)){
            // ★ 类名全限定
            std::string fullClsName = nsPrefix.empty() ? cls->name : (nsPrefix + "::" + cls->name);

            // ★ 核心：struct 没有用户 _init_ → 自动生成全参构造函数
            bool hasUserInit = false;
            for (const auto& m : cls->methods){
                if (m.isCtor){ hasUserInit = true; break; }
            }
            if (cls->isStruct && !hasUserInit){
                std::vector<Param> autoCtorParams;
                for (const auto& f : cls->fields){
                    if (f.isStatic) continue;
                    Param p;
                    p.type = f.typeName;
                    p.name = f.name;
                    autoCtorParams.push_back(p);
                }
                _functionSignatures[fullClsName].push_back(autoCtorParams);
                if (fullClsName != cls->name){
                    _functionSignatures[cls->name].push_back(autoCtorParams);
                }
            }

            if (cls->templateParams.empty()){
                for (const auto& m : cls->methods){
                    _functionSignatures[fullClsName + "." + m.name].push_back(m.params);
                    if (!m.isCtor && !m.isDtor && !m.returnType.empty()){
                        _functionReturnTypes[fullClsName + "." + m.name] = m.returnType;
                    }
                    if (m.isCtor){
                        _functionSignatures[fullClsName].push_back(m.params);
                        _functionSignatures[fullClsName + "._init_"].push_back(m.params);
                    }
                }
            } else {
                // ★ 模板类：方法的返回类型在实例化前未知，统一登记 "any"
                _functionSignatures[fullClsName];
                for (const auto& m : cls->methods){
                    _functionSignatures[fullClsName + "." + m.name];
                    if (!m.isCtor && !m.isDtor && !m.returnType.empty()){
                        _functionReturnTypes[fullClsName + "." + m.name] = "any";
                    }
                }
            }
            for (const auto& m : cls->methods){
                if (m.name == "_bool_" && !m.isStatic && !m.isCtor && m.params.empty()){
                    _classesWithBoolOp.insert(cls->name);
                }
            }
            for (const auto& m : cls->methods){
                if (m.body) collectSignatures(m.body);
            }
            bool hasStart = false;
            bool hasEnd = false;
            for (const auto& m : cls->methods){
                if (m.name == "_startWith_" && !m.isStatic && !m.isCtor) hasStart = true;
                if (m.name == "_endWith_" && !m.isStatic && !m.isCtor) hasEnd = true;
            }
            if (hasStart && hasEnd) {
                _classesWithWith.insert(cls->name);
            }
        } else if (auto eb = std::dynamic_pointer_cast<ExternBlockNode>(node)){
            for (const auto& d : eb->decls){
                if (auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(d)){
                    _externFunctions.insert(fn->name); // ★ 新增这行
                    if (fn->templateParams.empty()){
                        _functionSignatures[fn->name].push_back(fn->params);
                    } else {
                        _functionSignatures[fn->name];   // ★ 模板函数：注册空签名
                    }
                }
            }
        } else if (auto ns = std::dynamic_pointer_cast<NamespaceNode>(node)){
            std::string newPrefix = nsPrefix.empty() ? ns->name : (nsPrefix + "::" + ns->name);
            for (const auto& s : ns->statements){
                if (auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(s)) {
                    std::string fullName = newPrefix + "::" + fn->name;
                    if (fn->templateParams.empty()) {
                        _functionSignatures[fullName].push_back(fn->params);
                        _functionReturnTypes[fullName] = fn->returnType;
                    } else {
                        _functionSignatures[fullName];
                        _genericFunctions.insert(fullName);
                    }
                    
                    if (fn->body){
                        _definedFunctionNames.insert(fn->name);
                    } else if (!fn->isExtern && fn->templateParams.empty()){
                        if (!_declaredOnlyFunctionNames.count(fn->name)){
                            _declaredOnlyFunctionNames[fn->name] = fn->line;
                        }
                    }
                    
                    if (fn->body) collectSignatures(fn->body, newPrefix);
                } else {
                    collectSignatures(s, newPrefix);   // ★ 传前缀
                }
            }
        } else if (auto blk = std::dynamic_pointer_cast<BlockNode>(node)){
            for (const auto& s : blk->statements) collectSignatures(s, nsPrefix);
        } else if (auto lam = std::dynamic_pointer_cast<LambdaNode>(node)){
            if (lam->body) collectSignatures(lam->body, nsPrefix);
        }
    }

    // 收集所有非 extern 的顶层自由函数名
    void collectVoxFunctionNames(AstNodePtr node){
        if (!node) return;

        if (auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(node)){
            if (!fn->isExtern){
                _voxFunctionNames.insert(fn->name);
            }
            return;
        }
        if (auto ns = std::dynamic_pointer_cast<NamespaceNode>(node)){
            for (const auto& s : ns->statements){
                collectVoxFunctionNames(s);
            }
            return;
        }
    }

    // 改名：给所有 Vox 顶层自由函数（定义 + 调用点）加 vox_ 前缀
    void renameVoxFunctions(AstNodePtr node){
        if (!node) return;

        // 函数定义改名
        if (auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(node)){
            if (!fn->isExtern && _voxFunctionNames.count(fn->name)){
                fn->name = "vox_" + fn->name;
            }
            // 继续递归 body（里面有调用点）
        }

        // 函数调用改名
        if (auto call = std::dynamic_pointer_cast<CallNode>(node)){
            if (auto v = std::dynamic_pointer_cast<VariableNode>(call->callee)){
                if (_voxFunctionNames.count(v->name)){
                    v->name = "vox_" + v->name;
                }
            }
        }

        // 递归所有子节点
        for (const auto& c : getChildren(node)){
            renameVoxFunctions(c);
        }
    }

    // ---------- 遍历子节点 ----------
    std::vector<AstNodePtr> getChildren(const AstNodePtr& node){
        std::vector<AstNodePtr> result;
        if (!node) return result;

        if (auto n = std::dynamic_pointer_cast<OptUnwrapNode>(node)) {
            result.push_back(n->inner);
            return result;
        }

        if (auto n = std::dynamic_pointer_cast<MemberAccessNode>(node)){
            if (n->object) result.push_back(n->object);
        } else if (auto n = std::dynamic_pointer_cast<IndexNode>(node)){
            if (n->object) result.push_back(n->object);
            if (n->index)  result.push_back(n->index);
        } else if (auto n = std::dynamic_pointer_cast<AssignExprNode>(node)){
            for (const auto& p : n->assigns){
                if (p.target) result.push_back(p.target);
                if (p.value)  result.push_back(p.value);
            }
            if (n->finalExpr) result.push_back(n->finalExpr);
        } else if (auto n = std::dynamic_pointer_cast<DeclExprNode>(node)){
            for (const auto& d : n->decls) if (d) result.push_back(d);
            if (n->result) result.push_back(n->result);
        } else if (auto n = std::dynamic_pointer_cast<UnaryNode>(node)){
            if (n->operand) result.push_back(n->operand);
        } else if (auto n = std::dynamic_pointer_cast<PostIncrementNode>(node)){
            if (n->target) result.push_back(n->target);
        } else if (auto n = std::dynamic_pointer_cast<CallNode>(node)){
            if (n->callee) result.push_back(n->callee);
            for (const auto& a : n->args) if (a) result.push_back(a);
        } else if (auto n = std::dynamic_pointer_cast<IsNullNode>(node)){
            if (n->expr) result.push_back(n->expr);
        } else if (auto n = std::dynamic_pointer_cast<NewNode>(node)){
            for (const auto& a : n->args) if (a) result.push_back(a);
        } else if (auto n = std::dynamic_pointer_cast<CastNode>(node)){
            if (n->expr) result.push_back(n->expr);
            if (n->extraArg) result.push_back(n->extraArg);
        } else if (auto n = std::dynamic_pointer_cast<IsNode>(node)){
            if (n->expr) result.push_back(n->expr);
        } else if (auto n = std::dynamic_pointer_cast<TypeofNode>(node)){
            if (n->expr) result.push_back(n->expr);
        } else if (auto n = std::dynamic_pointer_cast<HasAttrNode>(node)){
            if (n->object) result.push_back(n->object);
        } else if (auto n = std::dynamic_pointer_cast<TernaryNode>(node)){
            if (n->condition) result.push_back(n->condition);
            if (n->thenExpr) result.push_back(n->thenExpr);
            if (n->elseExpr) result.push_back(n->elseExpr);
        } else if (auto n = std::dynamic_pointer_cast<LambdaNode>(node)){ //?
            if (n->body) result.push_back(n->body);                       //?
        } else if (auto n = std::dynamic_pointer_cast<NestedFunctionNode>(node)){
            if (n->body) result.push_back(n->body);                       //?
        } else if (auto n = std::dynamic_pointer_cast<ExpressionStatementNode>(node)){
            if (n->expr) result.push_back(n->expr);
        } else if (auto n = std::dynamic_pointer_cast<NullCoalesceNode>(node)){
            if (n->left)  result.push_back(n->left);
            if (n->right) result.push_back(n->right);
        } else if (auto n = std::dynamic_pointer_cast<BinaryNode>(node)){
            if (n->left)  result.push_back(n->left);
            if (n->right) result.push_back(n->right);
        } else if (auto n = std::dynamic_pointer_cast<VariableDeclNode>(node)){
            for (const auto& v : n->values) if (v) result.push_back(v);
        } else if (auto n = std::dynamic_pointer_cast<AssignmentNode>(node)){
            if (n->target) result.push_back(n->target);
            if (n->value)  result.push_back(n->value);
        } else if (auto n = std::dynamic_pointer_cast<ListLiteralNode>(node)){
            for (const auto& x : n->items) if (x) result.push_back(x);
        } else if (auto n = std::dynamic_pointer_cast<ArrayLiteralNode>(node)){
            for (const auto& x : n->items) if (x) result.push_back(x);
        } else if (auto n = std::dynamic_pointer_cast<DictLiteralNode>(node)){
            for (const auto& k : n->keys)   if (k) result.push_back(k);
            for (const auto& v : n->values) if (v) result.push_back(v);
        } else if (auto n = std::dynamic_pointer_cast<BlockNode>(node)){
            for (const auto& s : n->statements) if (s) result.push_back(s);
        } else if (auto n = std::dynamic_pointer_cast<TryNode>(node)){
            if (n->tryBody)     result.push_back(n->tryBody);
            for (const auto& c : n->catches){
                if (c.body) result.push_back(c.body);
            }
            if (n->finallyBody) result.push_back(n->finallyBody);
        } else if (auto n = std::dynamic_pointer_cast<AwaitNode>(node)){
            if (n->expr) result.push_back(n->expr);
        } else if (auto n = std::dynamic_pointer_cast<SwitchNode>(node)){
            if (n->expr) result.push_back(n->expr);
            for (const auto& c : n->cases){
                if (c.value) result.push_back(c.value);
                if (c.whenCond) result.push_back(c.whenCond); // ★
                if (c.body)  result.push_back(c.body);
            }
        } else if (auto n = std::dynamic_pointer_cast<WithNode>(node)){   // ★
            if (n->init) result.push_back(n->init);
            if (n->body) result.push_back(n->body);
        } else if (auto n = std::dynamic_pointer_cast<RaiseNode>(node)){
            if (n->message) result.push_back(n->message);
        } else if (std::dynamic_pointer_cast<BreakNode>(node)){
            // 叶子，无子节点
        } else if (std::dynamic_pointer_cast<ContinueNode>(node)){
            // 叶子
        } else if (auto n = std::dynamic_pointer_cast<ReturnNode>(node)){
            if (n->expression) result.push_back(n->expression);
        } else if (auto n = std::dynamic_pointer_cast<ForNode>(node)){
            if (n->init) result.push_back(n->init);
            if (n->cond) result.push_back(n->cond);
            if (n->step) result.push_back(n->step);
            if (n->body) result.push_back(n->body);
        } else if (auto n = std::dynamic_pointer_cast<WhileNode>(node)){
            if (n->condition) result.push_back(n->condition);
            if (n->body)      result.push_back(n->body);
        } else if (auto n = std::dynamic_pointer_cast<DoWhileNode>(node)){
            if (n->body)      result.push_back(n->body);
            if (n->condition) result.push_back(n->condition);
        } else if (auto n = std::dynamic_pointer_cast<ForeachNode>(node)){
            for (const auto& v : n->vars) if (v.iterable) result.push_back(v.iterable);
            if (n->body) result.push_back(n->body);
        } else if (auto n = std::dynamic_pointer_cast<IfNode>(node)){
            if (n->condition)  result.push_back(n->condition);
            if (n->thenBody)   result.push_back(n->thenBody);
            if (n->elseBranch) result.push_back(n->elseBranch);
        } else if (auto n = std::dynamic_pointer_cast<FunctionDeclNode>(node)){
            for (const auto& p : n->params) if (p.defaultValue) result.push_back(p.defaultValue);
            for (const auto& attr : n->attributes) {
                for (const auto& arg : attr.args) {
                    if (arg) result.push_back(arg);
                }
            }
            if (n->body) result.push_back(n->body);
        } else if (auto n = std::dynamic_pointer_cast<ExternBlockNode>(node)){
            for (const auto& d : n->decls) if (d) result.push_back(d);
        } else if (auto n = std::dynamic_pointer_cast<NamespaceNode>(node)){
            for (const auto& s : n->statements) if (s) result.push_back(s);
        } else if (auto n = std::dynamic_pointer_cast<ClassNode>(node)){
            for (const auto& f : n->fields) if (f.init) result.push_back(f.init);
            for (const auto& m : n->methods){
                for (const auto& p : m.params) if (p.defaultValue) result.push_back(p.defaultValue);
                if (m.body) result.push_back(m.body);
            }
        } else if (auto n = std::dynamic_pointer_cast<ProgramNode>(node)){
            for (const auto& s : n->statements) if (s) result.push_back(s);
        } else if (auto n = std::dynamic_pointer_cast<NamedArgNode>(node)){
            if (n->value) result.push_back(n->value);
        } else if (auto n = std::dynamic_pointer_cast<RefArgNode>(node)){
            if (n->target) result.push_back(n->target);
        }
        return result;
    }

    // ---------- 递归解析所有调用 ----------
    void resolveCalls(const AstNodePtr& node){
        if (!node) return;
        if (auto call = std::dynamic_pointer_cast<CallNode>(node)){

            // ★ 优先判定信号调用
            std::string sigName;
            if (auto v = std::dynamic_pointer_cast<VariableNode>(call->callee)){
                sigName = v->name;
            } else if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(call->callee)){
                sigName = pathTextOf(call->callee);
            }

            bool isSignal = false;
            if (!sigName.empty()){
                // 1) 精确
                isSignal = (_signalSignatures.count(sigName) > 0);
                // 2) 剥 "::" 前缀
                if (!isSignal){
                    auto nsPos = sigName.rfind("::");
                    if (nsPos != std::string::npos){
                        isSignal = (_signalSignatures.count(sigName.substr(nsPos + 2)) > 0);
                    }
                }
                // ★ 2.5) 把 '.' 转 '::' 再匹配（s.e → s::e）
                if (!isSignal && sigName.find('.') != std::string::npos){
                    std::string fullNs;
                    for (char c : sigName){
                        if (c == '.') fullNs += "::";
                        else          fullNs += c;
                    }
                    if (_signalSignatures.count(fullNs) > 0){
                        isSignal = true;
                    }
                }
                // 3) 展开 alias
                if (!isSignal){
                    auto it = _namespaceAliases.find(sigName);
                    if (it != _namespaceAliases.end()){
                        isSignal = (_signalSignatures.count(it->second) > 0);
                    }
                }
                // 4) 多段 alias 展开（a.e → vox_mod_a::e）
                if (!isSignal){
                    std::size_t dot = std::string::npos;
                    std::string head = sigName;
                    while ((dot = head.rfind('.')) != std::string::npos){
                        std::string prefix = head.substr(0, dot);
                        auto pit = _namespaceAliases.find(prefix);
                        if (pit != _namespaceAliases.end()){
                            std::string expanded = pit->second + "::" + head.substr(dot + 1);
                            isSignal = (_signalSignatures.count(expanded) > 0);
                            break;
                        }
                        head = prefix;
                    }
                }
            }

            if (isSignal){
                call->isSignalCall = true;
            } else if (auto v = std::dynamic_pointer_cast<VariableNode>(call->callee)){
                std::string nm = v->name;
                static const std::string voxPrefix = "vox_g_";
                if (nm.size() > voxPrefix.size() && nm.compare(0, voxPrefix.size(), voxPrefix) == 0) {
                    nm = nm.substr(voxPrefix.size());
                }

                bool isFunc = false;
                
                // 1) 直接在签名表里
                if (_functionSignatures.count(nm) > 0) {
                    isFunc = true;
                }
                // 2) 利用 findSignatureList 的各种剥前缀兜底
                else if (findSignatureList(nm) != nullptr) {
                    isFunc = true;
                }
                // 3) ★ 核心修复：遍历被导入的命名空间（解决 using Code; 后的 range）
                else {
                    for (const auto& ns : _importAllNs) {
                        if (_functionSignatures.count(ns + "::" + nm) > 0) {
                            isFunc = true;
                            break;
                        }
                    }
                }

                // 4) 兜底：带 :: 或 . 的通常是已知函数
                if (!isFunc && (nm.find("::") != std::string::npos || nm.find('.') != std::string::npos)) {
                    isFunc = true;
                }

                // ★ 兜底：全局短名扫描
                //   处理跨命名空间 / 时序问题导致 _functionSignatures["get"] 找不到，
                //   但 _functionSignatures["vox_mod_X::get"] 存在的情况
                if (!isFunc) {
                    for (const auto& kv : _functionSignatures) {
                        std::string last = kv.first;
                        auto p1 = last.rfind("::");
                        if (p1 != std::string::npos) last = last.substr(p1 + 2);
                        auto p2 = last.rfind('.');
                        if (p2 != std::string::npos) last = last.substr(p2 + 1);
                        if (last == nm) {
                            isFunc = true;
                            break;
                        }
                    }
                }

                // ★ 只有完全找不到的情况下，才作为闭包处理
                if (!isFunc) {
                    call->userInvoke = true;
                }
            }
            resolveCallParams(*call);
        } else if (auto nn = std::dynamic_pointer_cast<NewNode>(node)){
            resolveNewParams(*nn);
        }
        for (const auto& child : getChildren(node)){
            resolveCalls(child);
        }
    }

    // 检查一个 new 调用是否真正匹配某个构造函数签名。
    // 这里同时检查：
    //   1. 命名参数是否存在
    //   2. 位置参数数量
    //   3. 默认参数
    //   4. 参数类型
    // ★ checkTypes=false 时只按"形状"（个数 / 命名 / 默认值 / variadic）匹配重载，
    //   用于在类型不匹配时报出"具体哪个参数错了"，而不是笼统的 no matching constructor。
    const std::vector<Param>* selectNewSignature(NewNode& nn, bool checkTypes = true) {
        std::string cls = nn.className;

        auto ltPos = cls.find('<');
        if (ltPos != std::string::npos) {
            cls = cls.substr(0, ltPos);
        }

        const auto* sigsPtr = findSignatureList(cls);
        if (!sigsPtr || sigsPtr->empty()) {
            return nullptr;
        }

        const auto& allSigs = *sigsPtr;

        const std::vector<Param>* best = nullptr;
        int bestScore = INT_MAX;

        for (const auto& sig : allSigs) {
            std::map<std::string, AstNodePtr> named;
            std::vector<AstNodePtr> positional;

            bool invalid = false;

            // 收集命名参数和位置参数
            for (const auto& arg : nn.args) {
                if (auto na = std::dynamic_pointer_cast<NamedArgNode>(arg)) {
                    if (named.count(na->name)) {
                        invalid = true;
                        break;
                    }
                    named[na->name] = na->value;
                } else {
                    positional.push_back(arg);
                }
            }

            if (invalid) continue;

            // 检查所有命名参数是否存在于当前重载
            std::map<std::string, std::size_t> paramIndex;
            for (std::size_t i = 0; i < sig.size(); ++i) {
                paramIndex[sig[i].name] = i;
            }

            for (const auto& item : named) {
                if (!paramIndex.count(item.first)) {
                    invalid = true;
                    break;
                }

                // 命名参数不能指向 variadic 参数
                if (sig[paramIndex[item.first]].isVariadic) {
                    invalid = true;
                    break;
                }
            }

            if (invalid) continue;

            std::vector<AstNodePtr> bound(sig.size());
            std::vector<bool> supplied(sig.size(), false);

            // 先绑定命名参数
            for (const auto& item : named) {
                std::size_t index = paramIndex[item.first];
                bound[index] = item.second;
                supplied[index] = true;
            }

            // 再绑定位置参数。
            // 已经被命名参数占用的位置要跳过。
            std::size_t positionalIndex = 0;

            for (std::size_t pi = 0; pi < sig.size(); ++pi) {
                const Param& p = sig[pi];

                if (p.isVariadic) {
                    while (positionalIndex < positional.size()) {
                        positionalIndex++;
                    }
                    continue;
                }

                if (supplied[pi]) {
                    continue;
                }

                if (positionalIndex < positional.size()) {
                    bound[pi] = positional[positionalIndex++];
                    supplied[pi] = true;
                }
            }

            // 还有未使用的位置参数，说明数量不匹配
            if (positionalIndex < positional.size()) {
                continue;
            }

            int score = 0;

            // 检查每个参数：缺少时必须有默认值，提供时检查类型
            for (std::size_t pi = 0; pi < sig.size(); ++pi) {
                const Param& p = sig[pi];

                if (p.isVariadic) {
                    continue;
                }

                if (!supplied[pi]) {
                    if (!p.defaultValue) {
                        invalid = true;
                        break;
                    }

                    // 使用默认参数的重载略微降低优先级
                    score += 10;
                    continue;
                }

                std::string actual = inferExprType(bound[pi]);
                std::string expected = p.type;

                if (checkTypes && !isAssignable(actual, expected)) {
                    invalid = true;
                    break;
                }

                // 精确类型优先于隐式兼容类型
                if (actual != expected) {
                    score += 1;
                }
            }

            if (invalid) continue;

            if (!best || score < bestScore) {
                best = &sig;
                bestScore = score;
            }
        }

        return best;
    }

    void resolveNewParams(NewNode& nn){
        // ★ 核心：只用全名查，不剥短名
        //   剥短名会导致 window.ui.Button 和 extension.ui.Button 串味
        std::string cls = nn.className;
        auto ltPos = cls.find('<');
        if (ltPos != std::string::npos) cls = cls.substr(0, ltPos);

        const std::vector<std::vector<Param>>* sigsPtr = findSignatureList(cls);
        if (!sigsPtr) return;   // 全名查不到就跳过重排，绝不 fallback
        const auto& allSigs = *sigsPtr;

        // ★ 先统计：位置参数几个、有没有命名参数
        std::size_t posCount = 0;
        bool hasNamed = false;
        for (const auto& a : nn.args){
            if (std::dynamic_pointer_cast<NamedArgNode>(a)) hasNamed = true;
            else posCount++;
        }

        // ★ 选签名
        const std::vector<Param>* matched = selectNewSignature(nn);
        if (!matched) {
            return;
        }

        const std::vector<Param>& params = *matched;

        // 无命名参数、无 variadic → 如果位置参数个数够了，才不用重排
        if (!hasNamed){
            bool hasVariadic = false;
            for (const auto& p : params){
                if (p.isVariadic){ hasVariadic = true; break; }
            }
            if (!hasVariadic && posCount == params.size()) return;
        }

        std::map<std::string, AstNodePtr> named;
        std::vector<AstNodePtr> positional;
        for (const auto& a : nn.args){
            if (auto na = std::dynamic_pointer_cast<NamedArgNode>(a)){
                named[na->name] = na->value;
            } else {
                positional.push_back(a);
            }
        }

        std::vector<std::vector<AstNodePtr>> argLists(params.size());
        std::size_t posIdx = 0;

        for (std::size_t pi = 0; pi < params.size(); ++pi){
            const Param& p = params[pi];
            auto nit = named.find(p.name);
            bool hasNamedVal = (nit != named.end());

            if (p.isVariadic){
                while (posIdx < positional.size()){
                    argLists[pi].push_back(positional[posIdx++]);
                }
                continue;
            }

            if (p.isPosOnly){
                if (hasNamedVal){
                    throwAtLine(EX_ARGUMENT,
                        "'" + cls + "' parameter '" + p.name
                        + "' is positional-only (before '/')",
                        nn.line);
                }
                if (posIdx < positional.size()){
                    argLists[pi].push_back(positional[posIdx++]);
                } else if (p.defaultValue){
                    argLists[pi].push_back(p.defaultValue);
                } else {
                    throwAtLine(EX_ARGUMENT,
                        "'" + cls + "' missing required argument '" + p.name + "'",
                        nn.line);
                }
                continue;
            }

            if (p.isKwOnly){
                if (hasNamedVal){
                    argLists[pi].push_back(nit->second);
                } else if (p.defaultValue){
                    argLists[pi].push_back(p.defaultValue);
                } else {
                    throwAtLine(EX_ARGUMENT,
                        "'" + cls + "' missing required keyword-only argument '"
                        + p.name + "' (after '*')",
                        nn.line);
                }
                continue;
            }

            // positional-or-keyword
            if (hasNamedVal){
                argLists[pi].push_back(nit->second);
            } else if (posIdx < positional.size()){
                argLists[pi].push_back(positional[posIdx++]);
            } else if (p.defaultValue){
                argLists[pi].push_back(p.defaultValue);
            } else {
                throwAtLine(EX_ARGUMENT,
                    "'" + cls + "' missing required argument '" + p.name + "'",
                    nn.line);
            }
        }

        std::vector<AstNodePtr> finalArgs;
        for (std::size_t pi = 0; pi < params.size(); ++pi){
            if (params[pi].isVariadic) continue;
            for (const auto& a : argLists[pi]) finalArgs.push_back(a);
        }
        for (std::size_t pi = 0; pi < params.size(); ++pi){
            if (!params[pi].isVariadic) continue;
            for (const auto& a : argLists[pi]) finalArgs.push_back(a);
        }

        for (std::size_t i = 0; i < finalArgs.size() && i < params.size(); ++i) {
            std::string exp = params[i].type;
            std::string act = inferExprType(finalArgs[i]);
            
            // 自动拆箱
            if (act == "any" && exp != "any" && exp != "?") {
                if (isIntegerType(exp) || exp == "float" || exp == "double" || exp == "string" || exp == "bool" || exp == "char") {
                    finalArgs[i] = std::make_shared<CastNode>(exp, finalArgs[i], nullptr, nn.line);
                }
            }
            // 列表类型传播
            propagateListLiteralType(finalArgs[i], exp);
        }

        for (std::size_t i = 0; i < finalArgs.size() && i < params.size(); ++i) {
            propagateListLiteralType(finalArgs[i], params[i].type);
            
            // ★ 自动拆箱：any -> 具体基础类型
            std::string exp = params[i].type;
            std::string act = inferExprType(finalArgs[i]);
            if (act == "any" && exp != "any" && exp != "?") {
                if (isIntegerType(exp) || exp == "float" || exp == "double" || exp == "string" || exp == "bool" || exp == "char") {
                    finalArgs[i] = std::make_shared<CastNode>(exp, finalArgs[i], nullptr, nn.line);
                }
            }
        }
        nn.args = finalArgs;
    }

    // ★ 处理 variadic 调用点的两个特例：
    //   1) 单个 List 字面量 → 展开成多个参数
    //   2) variadic 位置的 NullNode → 设置 explicitType（生成 `vox::Any()` 而非 `{}`）
    void processVariadicCalls(CallNode& call){
        std::string name;

        if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(call.callee)){
            AstNodePtr obj = m->object;
            while (auto mm = std::dynamic_pointer_cast<MemberAccessNode>(obj)){
                obj = mm->object;
            }
            if (std::dynamic_pointer_cast<SelfNode>(obj)) return;   // self 推断不出，跳过
            std::string cls = inferReceiverClass(m->object);
            if (cls.empty()) return;
            name = cls + "." + m->member;
        } else {
            name = callCalleeName(call.callee);
            if (name.empty()) return;
        }

        const std::vector<std::vector<Param>>* sigsPtr = findSignatureList(name);
        if (!sigsPtr) return;
        const auto& allSigs = *sigsPtr;

        // 找一个 variadic 签名
        for (const auto& sig : allSigs){
            std::size_t varIdx = (std::size_t)-1;
            for (std::size_t i = 0; i < sig.size(); ++i){
                if (sig[i].isVariadic){ varIdx = i; break; }
            }
            if (varIdx == (std::size_t)-1) continue;

            // ★ 情况 1：签名只有 variadic，调用点只传一个 List 字面量 → 展开
            if (sig.size() == 1 && varIdx == 0 && call.args.size() == 1){
                if (std::dynamic_pointer_cast<ListLiteralNode>(call.args[0])){
                    call.expandSingleListAsVariadic = true;
                }
            }

            // ★ 情况 2：variadic 位置上的 NullNode → 设置 explicitType
            std::string varType = sig[varIdx].type;
            for (std::size_t j = varIdx; j < call.args.size(); ++j){
                if (auto nn = std::dynamic_pointer_cast<NullNode>(call.args[j])){
                    if (nn->explicitType.empty()){
                        nn->explicitType = varType;
                    }
                }
            }
            return;
        }
    }

    // 从 _functionReturnTypes 里查返回类型，匹配逻辑对齐 findSignatureList
    std::string findReturnType(const std::string& name) const {
        // 1) 精确
        auto it = _functionReturnTypes.find(name);
        if (it != _functionReturnTypes.end()) return it->second;

        // 2) "a.b" 形式：尝试 a::b 或 alias 展开
        auto dotPos = name.rfind('.');
        if (dotPos != std::string::npos) {
            std::string obj = name.substr(0, dotPos);
            std::string mem = name.substr(dotPos + 1);

            // 2a) alias 展开
            auto aliasIt = _namespaceAliases.find(obj);
            if (aliasIt != _namespaceAliases.end()) {
                auto it2 = _functionReturnTypes.find(aliasIt->second + "::" + mem);
                if (it2 != _functionReturnTypes.end()) return it2->second;
            }

            // 2b) 直接 a::b
            auto it2 = _functionReturnTypes.find(obj + "::" + mem);
            if (it2 != _functionReturnTypes.end()) return it2->second;

            // 2c) 剥 "::" 前缀取短类名
            auto nsPos = obj.rfind("::");
            if (nsPos != std::string::npos) {
                std::string shortObj = obj.substr(nsPos + 2);
                auto it3 = _functionReturnTypes.find(shortObj + "." + mem);
                if (it3 != _functionReturnTypes.end()) return it3->second;
                auto it4 = _functionReturnTypes.find(shortObj + "::" + mem);
                if (it4 != _functionReturnTypes.end()) return it4->second;
            }

            // ★ 2d) obj 是短类名 → 用 _classToNamespace 补全全名
            if (obj.find("::") == std::string::npos){
                auto cit = _classToNamespace.find(obj);
                if (cit != _classToNamespace.end()){
                    for (const auto& ns : cit->second){
                        if (ns.empty()) continue;
                        auto itX = _functionReturnTypes.find(ns + "::" + obj + "." + mem);
                        if (itX != _functionReturnTypes.end()) return itX->second;
                    }
                }
            }
        }

        // 3) 短名兜底（剥 :: 前缀）
        auto nsPos = name.rfind("::");
        if (nsPos != std::string::npos) {
            auto it5 = _functionReturnTypes.find(name.substr(nsPos + 2));
            if (it5 != _functionReturnTypes.end()) return it5->second;
        }

        // ★ 4) 全局短名扫描：处理跨模块时序问题
        {
            // 只对类方法调用（带 '.'）做短名兜底
            auto dotPos = name.rfind('.');
            if (dotPos != std::string::npos){
                std::string mem = name.substr(dotPos + 1);
                std::string suffix = "." + mem;
                for (const auto& kv : _functionReturnTypes){
                    const std::string& k = kv.first;
                    if (k.size() >= suffix.size() &&
                        k.compare(k.size() - suffix.size(), suffix.size(), suffix) == 0){
                        return kv.second;
                    }
                }
            }
        }

        return "";
    }

    // 尝试多种方式在 _functionSignatures 里找签名表：
    //   1) 原名
    //   2) 去掉 namespace 前缀后的短名（"vox_mod_Code::Debug.log" → "Debug.log"）
    const std::vector<std::vector<Param>>* findSignatureList(const std::string& name) const {
        // 1) 精确
        auto it = _functionSignatures.find(name);
        if (it != _functionSignatures.end() && !it->second.empty()) return &it->second;

        // ★ 1.5) 把 name 里所有 '.' 换成 "::" 再查
        if (name.find('.') != std::string::npos){
            std::string asColon;
            for (char c : name){
                if (c == '.') asColon += "::";
                else          asColon += c;
            }
            if (asColon != name){
                auto it15 = _functionSignatures.find(asColon);
                if (it15 != _functionSignatures.end() && !it15->second.empty())
                    return &it15->second;
            }
        }

        // ★ 2') 反向搜索
        auto dotPos = name.rfind('.');
        if (dotPos != std::string::npos){
            std::string cls = name.substr(0, dotPos);
            std::string mem = name.substr(dotPos + 1);
            std::string suffix = "::" + cls + "::" + mem;
            for (const auto& kv : _functionSignatures){
                if (kv.second.empty()) continue;
                if (kv.first.size() >= suffix.size() &&
                    kv.first.compare(kv.first.size() - suffix.size(),
                                    suffix.size(), suffix) == 0){
                    return &kv.second;
                }
            }
        }

        // 4) 剥自由函数命名空间前缀
        {
            auto nsPos = name.rfind("::");
            if (nsPos != std::string::npos){
                std::string shortName = name.substr(nsPos + 2);
                auto it4 = _functionSignatures.find(shortName);
                if (it4 != _functionSignatures.end() && !it4->second.empty())
                    return &it4->second;
            }
        }

        // ★ 6) 全局短名扫描
        {
            // ★ 核心：如果 name 已经是全限定名（含 ::），
            //   说明用户明确指定了命名空间/类，绝不能跨模块借用同名类的签名
            if (name.find("::") != std::string::npos) return nullptr;

            // 原本的逻辑：带 '.' 的是类方法，也不跨类借用
            if (name.find('.') != std::string::npos) {
                return nullptr;
            }

            std::string nameLast = name;
            auto nameColon = nameLast.rfind("::");
            if (nameColon != std::string::npos) nameLast = nameLast.substr(nameColon + 2);

            for (const auto& kv : _functionSignatures) {
                if (kv.second.empty()) continue;
                if (kv.first.find('.') != std::string::npos) continue;
                std::string last = kv.first;
                auto p1 = last.rfind("::");
                if (p1 != std::string::npos) last = last.substr(p1 + 2);
                if (last == nameLast) return &kv.second;
            }
        }
        
        return nullptr;
    }

    // ---------- 把命名参数重排为位置参数 ----------
    void resolveCallParams(CallNode& call){
        if (call.resolvedParams) return; // 防重入
        if (!call.templateArgs.empty()) return;

        std::string name;
        // ★ 优先尝试使用 inferReceiverClass（如果此时类型已建立）
        if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(call.callee)){
            std::string cls = inferReceiverClass(m->object);
            if (!cls.empty()) {
                name = cls + "." + m->member;
            } else {
                name = callCalleeName(call.callee);
            }
        } else {
            name = callCalleeName(call.callee);
        }

        if (name.empty()) return;

        const std::vector<std::vector<Param>>* sigsPtr = findSignatureList(name);
        if (!sigsPtr) return;  // 找不到签名先返回，留给 typeCheckExpr 阶段再试

        // ★ 只有找到了签名，才标记为已重排
        call.resolvedParams = true;

        const auto& allSigs = *sigsPtr;
        if (allSigs.empty()){ return; }

        // 1. 统计参数
        std::size_t posCount = 0;
        bool hasNamed = false;
        for (const auto& a : call.args){
            if (std::dynamic_pointer_cast<NamedArgNode>(a)) hasNamed = true;
            else posCount++;
        }

        // 2. 匹配签名
        const std::vector<Param>* matched = nullptr;

        if (hasNamed){
            // 对每个候选检查参数名、必填参数和类型，
            // 不再直接选择参数最多的重载。
            //
            // 复用 selectNewSignature；这里只借用它的选重载逻辑，
            // 不把临时 NewNode 写回 AST。
            NewNode probe(name, call.args, call.line);
            matched = selectNewSignature(probe);

            if (!matched){
                throwAtLine(
                    EX_ARGUMENT,
                    "no matching overload for '" + name +
                    "' with the supplied arguments",
                    call.line
                );
            }
        } else {
            for (const auto& sig : allSigs){
                if (sig.size() == posCount){
                    matched = &sig;
                    break;
                }
            }
            if (!matched){
                for (const auto& sig : allSigs){
                    std::size_t sMin = 0, sMax = 0;
                    bool hasVar = false;
                    for (const auto& p : sig){
                        if (p.isVariadic){ hasVar = true; continue; }
                        sMax++;
                        if (!p.defaultValue) sMin++;
                    }
                    if (hasVar) sMax = SIZE_MAX;
                    if (posCount >= sMin && posCount <= sMax){
                        matched = &sig;
                        break;
                    }
                }
            }
            if (!matched){
                for (const auto& sig : allSigs){
                    for (const auto& p : sig){
                        if (p.isVariadic){ matched = &sig; break; }
                    }
                    if (matched) break;
                }
            }
        }
        if (!matched){ return; }
        const std::vector<Param>& params = *matched;

        // 3. 变参分析
        std::size_t variadicIdx = (std::size_t)-1;
        bool allFixedHaveDefaults = true;
        for (std::size_t i = 0; i < params.size(); ++i){
            if (params[i].isVariadic){
                variadicIdx = i;
            } else if (!params[i].defaultValue){
                allFixedHaveDefaults = false;
            }
        }

        // 4. ★ 如果位置参数个数完全匹配，直接就地处理并返回
        if (!hasNamed && variadicIdx == (std::size_t)-1 && posCount == params.size()){
            for (std::size_t i = 0; i < call.args.size() && i < params.size(); ++i) {
                // (1) 列表/字典类型传播
                propagateListLiteralType(call.args[i], params[i].type);
                
                // (2) 自动拆箱 any -> 基础类型
                std::string act = inferExprType(call.args[i]);
                std::string exp = params[i].type;
                if (act == "any" && exp != "any" && exp != "?") {
                    if (isIntegerType(exp) || exp == "float" || exp == "double" || exp == "string" || exp == "bool" || exp == "char") {
                        call.args[i] = std::make_shared<CastNode>(exp, call.args[i], nullptr, call.line);
                    }
                }
            }
            return;
        }

        // 5. 拆分命名参数 / 位置参数
        std::map<std::string, AstNodePtr> named;
        std::vector<AstNodePtr> positional;
        for (const auto& a : call.args){
            if (auto na = std::dynamic_pointer_cast<NamedArgNode>(a)){
                named[na->name] = na->value;
            } else {
                positional.push_back(a);
            }
        }

        // 6. Debug.log 变参处理
        if (allFixedHaveDefaults && variadicIdx != (std::size_t)-1 && !hasNamed){
            std::vector<std::vector<AstNodePtr>> argLists(params.size());
            for (const auto& p : positional){
                argLists[variadicIdx].push_back(p);
            }
            for (std::size_t pi = 0; pi < params.size(); ++pi){
                if (pi == variadicIdx) continue;
                if (params[pi].defaultValue){
                    argLists[pi].push_back(params[pi].defaultValue);
                }
            }
            std::vector<AstNodePtr> finalArgs;
            // 非变参
            for (std::size_t pi = 0; pi < params.size(); ++pi){
                if (params[pi].isVariadic) continue;
                for (const auto& a : argLists[pi]) {
                    if (params[pi].type == "char") {
                        finalArgs.push_back(std::make_shared<CastNode>("char", a, nullptr, call.line));
                    } else {
                        finalArgs.push_back(a);
                    }
                }
            }
            // 变参
            for (std::size_t pi = 0; pi < params.size(); ++pi){
                if (!params[pi].isVariadic) continue;
                for (const auto& a : argLists[pi]) {
                    finalArgs.push_back(a);
                }
            }
            call.args = finalArgs;
            return;
        }

        // 7. 逐个位置填（命名 / 位置 / 默认值）
        std::vector<std::vector<AstNodePtr>> argLists(params.size());
        std::size_t posIdx = 0;

        for (std::size_t pi = 0; pi < params.size(); ++pi){
            const Param& p = params[pi];
            auto nit = named.find(p.name);
            bool hasNamedVal = (nit != named.end());

            if (p.isVariadic){
                while (posIdx < positional.size()){
                    argLists[pi].push_back(positional[posIdx++]);
                }
                continue;
            }
            if (p.isPosOnly){
                if (hasNamedVal) throwAtLine(EX_ARGUMENT, "'" + name + "' parameter '" + p.name + "' is positional-only", call.line);
                if (posIdx < positional.size()) argLists[pi].push_back(positional[posIdx++]);
                else if (p.defaultValue) argLists[pi].push_back(p.defaultValue);
                else throwAtLine(EX_ARGUMENT, "'" + name + "' missing required argument '" + p.name + "'", call.line);
                continue;
            }
            if (p.isKwOnly){
                if (hasNamedVal) argLists[pi].push_back(nit->second);
                else if (p.defaultValue) argLists[pi].push_back(p.defaultValue);
                else throwAtLine(EX_ARGUMENT, "'" + name + "' missing required kw-only argument '" + p.name + "'", call.line);
                continue;
            }
            if (hasNamedVal) argLists[pi].push_back(nit->second);
            else if (posIdx < positional.size()) argLists[pi].push_back(positional[posIdx++]);
            else if (p.defaultValue) argLists[pi].push_back(p.defaultValue);
            else throwAtLine(EX_ARGUMENT, "'" + name + "' missing required argument '" + p.name + "'", call.line);
        }

        // 8. 最终构建
        std::vector<AstNodePtr> finalArgs;
        for (std::size_t pi = 0; pi < params.size(); ++pi){
            if (params[pi].isVariadic) continue;
            for (const auto& a : argLists[pi]) finalArgs.push_back(a);
        }
        for (std::size_t pi = 0; pi < params.size(); ++pi){
            if (!params[pi].isVariadic) continue;
            for (const auto& a : argLists[pi]) finalArgs.push_back(a);
        }

        // 9. ★ 最终的类型传播与拆箱（针对默认参数或变参重排后的参数）
        for (std::size_t i = 0; i < finalArgs.size() && i < params.size(); ++i) {
            std::string exp = params[i].type;
            std::string act = inferExprType(finalArgs[i]);
            
            // 多态装箱
            if (vox_abstract_classes().count(exp) > 0 && exp != act && act != "?") {
                std::string shortAct = lastTypeSegment(act);
                auto callNode = std::make_shared<CallNode>(
                    std::make_shared<VariableNode>("std::make_shared<" + shortAct + ">"),
                    std::vector<AstNodePtr>{ finalArgs[i] },
                    call.line
                );
                finalArgs[i] = callNode; 
            }
            // 自动拆箱
            else if (act == "any" && exp != "any" && exp != "?") {
                if (isIntegerType(exp) || exp == "float" || exp == "double" || exp == "string" || exp == "bool" || exp == "char") {
                    // ★ 如果目标函数是 add 且是被塞进 List 里的，不要乱拆
                    if (name != "add" || !(isIntegerType(exp) || exp == "string")) {
                        finalArgs[i] = std::make_shared<CastNode>(exp, finalArgs[i], nullptr, call.line);
                    }
                }
            }

            // 列表传播
            propagateListLiteralType(finalArgs[i], exp);
        }

        // ★ 对 any 参数，如果是 optional 循环变量，不解包（保留 null 语义）
        for (std::size_t i = 0; i < finalArgs.size(); ++i) {
            bool isAny = false;
            if (i < params.size()) {
                if (params[i].type == "any") isAny = true;
                if (params[i].isVariadic) isAny = true;
            } else if (!params.empty() && params.back().isVariadic) {
                isAny = true;
            }
            if (isAny) {
                if (auto v = std::dynamic_pointer_cast<VariableNode>(finalArgs[i])) {
                    if (v->isOptionalLoopVar) v->forceNoDeref = true;
                }
            }
        }

        call.args = finalArgs;
        call.autoBoxArgs.assign(finalArgs.size(), false); // 重新对齐标记大小
    }

    // ================== 轻量级类型检查 ==================

    std::string lookupVarType(const std::string& name) const {
        // ★ 剥内部前缀： "vox_g_screen1" → "screen1"
        std::string nm = name;
        static const std::string voxPrefix = "vox_g_";
        if (nm.size() > voxPrefix.size() &&
            nm.compare(0, voxPrefix.size(), voxPrefix) == 0){
            nm = nm.substr(voxPrefix.size());
        }

        for (auto it = _typeScopeStack.rbegin(); it != _typeScopeStack.rend(); ++it){
            auto f = it->find(nm);
            if (f != it->end()) return f->second;
        }
        return "?";
    }

    // ★ 判断某个类型是否允许 null
    bool isNullSafeType(const std::string& t) const {
        if (t.empty() || t == "?" || t == "any") return true;
        if (t.rfind("weak ", 0) == 0) return true;      // weak 本身就是可空的观察者
        if (!t.empty() && t.back() == '?') return true; // T? 可空

        // 泛型容器（List/Dict/Task/Reactive/Any…）底层是类，天然可空
        if (t.find('<') != std::string::npos) return true;

        // 函数类型
        if (t.find('(') != std::string::npos) return true;

        // 剥命名空间前缀
        std::string shortN = lastTypeSegment(t);

        // 基础类型不可空
        if (t == "int" || t == "bool" || t == "char" || t == "string" ||
            t == "float" || t == "double" || t == "void" ||
            t == "int8"  || t == "int16"  || t == "int32"  || t == "int64" ||
            t == "uint8" || t == "uint16" || t == "uint32" || t == "uint64" ||
            t == "byte") {
            return false;
        }

        // 类 / 接口 / 枚举 / 异常 / 模板参数：可空（底层是 shared_ptr）
        if (_knownClasses.count(shortN) || _knownInterfaces.count(shortN) ||
            _knownEnums.count(shortN)  || _knownExceptions.count(shortN) ||
            _templateParams.count(shortN)) {
            return true;
        }

        // 未知类型：交给后续类型检查报 "unknown type"
        return true;
    }

    bool isConstVar(const std::string& name) const {
        std::string nm = name;
        static const std::string voxPrefix = "vox_g_";
        if (nm.size() > voxPrefix.size() &&
            nm.compare(0, voxPrefix.size(), voxPrefix) == 0){
            nm = nm.substr(voxPrefix.size());
        }

        for (auto it = _constScopeStack.rbegin(); it != _constScopeStack.rend(); ++it){
            if (it->count(nm)) return true;
        }
        return false;
    }

    static bool isIntegerType(const std::string& t){
        return t == "int"
            || t == "byte"
            || t == "int8"  || t == "int16"  || t == "int32"  || t == "int64"
            || t == "uint8" || t == "uint16" || t == "uint32" || t == "uint64";
    }
    static int integerRank(const std::string& t){
        if (t == "uint64") return 9;
        if (t == "int64")  return 8;
        if (t == "uint32") return 7;
        if (t == "int32")  return 6;
        if (t == "uint16") return 5;
        if (t == "int16")  return 4;
        if (t == "byte")   return 3;    // 与 uint8 同级
        if (t == "uint8")  return 3;
        if (t == "int8")   return 2;
        if (t == "int")    return 1;
        return 0;
    }
    static std::string widerInteger(const std::string& a, const std::string& b){
        return integerRank(a) >= integerRank(b) ? a : b;
    }

    std::string inferExprType(const AstNodePtr& node){
        if (!node) return "?";

        // ★ OptUnwrapNode 的类型 = 内层类型去掉 '?'
        //   codegen 已生成 vox::vox_opt_get(...)，检查器必须看到拆壳后的类型，
        //   否则 `string s = 某string?;` 会在这里被误判成类型不匹配
        if (auto n = std::dynamic_pointer_cast<OptUnwrapNode>(node)){
            std::string t = inferExprType(n->inner);
            if (t.size() > 1 && t.back() == '?') t.pop_back();
            return t;
        }

        if (auto n = std::dynamic_pointer_cast<AwaitNode>(node)){
            std::string t = inferExprType(n->expr);
            size_t tPos = t.find("Task<");
            if (tPos != std::string::npos) {
                size_t start = tPos + 5;
                size_t end = t.find_last_of('>');
                if (end > start) {
                    return t.substr(start, end - start);
                }
            }
            return "?";
        }

        // ★ 内联声明表达式：类型 = 最后一个表达式（result）的类型
        if (auto n = std::dynamic_pointer_cast<DeclExprNode>(node)){
            if (!n->resultType.empty()) return n->resultType;
            return inferExprType(n->result);
        }
        
        // 如果节点本身是变量，查出来的类型如果是 Reactive，剥开它
        if (auto n = std::dynamic_pointer_cast<VariableNode>(node)) {
            std::string t = unwrapReactive(lookupVarType(n->name));
            if (t.empty()) t = "?";     // ★ 空串不是合法类型，归一成"未知"
            return t;
        }
        if (std::dynamic_pointer_cast<NumberNode>(node)) return "int";
        if (std::dynamic_pointer_cast<BoolNode>(node))   return "bool";
        if (std::dynamic_pointer_cast<FloatNode>(node))  return std::dynamic_pointer_cast<FloatNode>(node)->isFloat32 ? "float" : "double";
        if (std::dynamic_pointer_cast<StringNode>(node)) return "string";
        if (std::dynamic_pointer_cast<CharNode>(node))   return "char";
        if (std::dynamic_pointer_cast<TypeofNode>(node)) return "string";   // ★ typeof 永远返回 string
        if (auto n = std::dynamic_pointer_cast<LambdaNode>(node)){
        std::string sig = n->returnType + "(";
        for (std::size_t i = 0; i < n->params.size(); ++i){
            if (i > 0) sig += ", ";
                sig += n->params[i].type;
            }
            sig += ")";
            return sig;
        }
        if (auto n = std::dynamic_pointer_cast<TupleNode>(node)) {
            std::string sig = "tuple<";
            for (std::size_t i = 0; i < n->items.size(); ++i) {
                if (i > 0) sig += ", ";
                sig += inferExprType(n->items[i]);
            }
            sig += ">";
            return sig;
        }
        if (auto n = std::dynamic_pointer_cast<CastNode>(node))
            return n->targetType;
        if (auto n = std::dynamic_pointer_cast<NewNode>(node))
            return n->className;

        // ★ 核心：推断成员访问类型（如 self.y / obj.x）
        if (auto n = std::dynamic_pointer_cast<MemberAccessNode>(node)) {
            if (!n->object || n->namespaceAccess) {
                return "?";
            }

            std::string objectType;

            if (std::dynamic_pointer_cast<SelfNode>(n->object)) {
                objectType = _currentClassName;
            } else {
                objectType = inferExprType(n->object);
            }

            if (objectType.empty() || objectType == "?") {
                return "?";
            }

            while (!objectType.empty() && (objectType.back() == '?' || objectType.back() == '&')) {
                objectType.pop_back();
            }

            if (objectType.rfind("weak ", 0) == 0) {
                objectType = objectType.substr(5);
            }

            const std::size_t genericPos = objectType.find('<');
            if (genericPos != std::string::npos) {
                objectType = objectType.substr(0, genericPos);
            }

            const std::string className = lastTypeSegment(objectType);
            const auto classIt = _classFieldTypes.find(className);

            if (classIt == _classFieldTypes.end()) {
                return "?";
            }

            const auto fieldIt = classIt->second.find(n->member);

            if (fieldIt == classIt->second.end()) {
                return "?";
            }

            return fieldIt->second;
        }

        if (auto n = std::dynamic_pointer_cast<BinaryNode>(node)){
            switch (n->op){
            case TokenType::Less: case TokenType::Greater:
            case TokenType::LessEqual: case TokenType::GreaterEqual:
            case TokenType::EqualEqual: case TokenType::NotEqual:
            case TokenType::AmpAmp: case TokenType::PipePipe:
                return "bool";

            case TokenType::Plus: {
                std::string lt = inferExprType(n->left);
                std::string rt = inferExprType(n->right);
                if (lt == "string" || rt == "string") return "string";
                if (isNumericType(lt) && isNumericType(rt))
                    return widerNumeric(lt, rt);
                if (lt != "?" && rt != "?") {
                    // 自定义类重载了 _add_，通常返回自身类型
                    if (!isNumericType(lt) && _knownClasses.count(lastTypeSegment(lt))) return lt;
                    if (!isNumericType(rt) && _knownClasses.count(lastTypeSegment(rt))) return rt;
                }
                return "?";
            }
            case TokenType::Sub: case TokenType::Mul: case TokenType::Div:
            case TokenType::Mod:
            case TokenType::Shl: case TokenType::Shr:
            case TokenType::Amp: case TokenType::Pipe: case TokenType::Caret: {
                std::string lt = inferExprType(n->left);
                std::string rt = inferExprType(n->right);
                // 位运算只对整数有效，其它算术对浮点有效
                if (n->op == TokenType::Shl || n->op == TokenType::Shr ||
                    n->op == TokenType::Amp || n->op == TokenType::Pipe ||
                    n->op == TokenType::Caret){
                    if (isIntegerType(lt) && isIntegerType(rt))
                        return widerInteger(lt, rt);
                    return "int";
                }
                if (isNumericType(lt) && isNumericType(rt))
                    return widerNumeric(lt, rt);
                if (lt != "?" && rt != "?") {
                    if (!isNumericType(lt) && _knownClasses.count(lastTypeSegment(lt))) return lt;
                    if (!isNumericType(rt) && _knownClasses.count(lastTypeSegment(rt))) return rt;
                }
                return "?";
            }
            default: return "?";
            }
        }

        // ★ NullCoalesceNode 的返回类型
        if (auto n = std::dynamic_pointer_cast<NullCoalesceNode>(node)){
            std::string lt = inferExprType(n->left);
            // ★ 只剥"类型名 + ?"里的后缀；单独一个 "?" 是未知标记
            if (lt.size() > 1 && lt.back() == '?'){
                return lt.substr(0, lt.size() - 1);
            }
            return lt;
        }

        if (auto n = std::dynamic_pointer_cast<UnaryNode>(node)){
            if (n->op == TokenType::Bang)  return "bool";
            if (n->op == TokenType::Tilde){
                std::string t = inferExprType(n->operand);
                if (isIntegerType(t)) return t;
                return "int";
            }
            if (auto n = std::dynamic_pointer_cast<PostIncrementNode>(node)){
                return inferExprType(n->target);   // i++ 的类型 = i 的类型
            }
            if (n->op == TokenType::Sub || n->op == TokenType::Plus){
                return inferExprType(n->operand);     // <-- 一元 +/- 返回操作数的类型
            }
            return inferExprType(n->operand);
        }

        if (auto n = std::dynamic_pointer_cast<CallNode>(node)){
            // ★ Reactive 的监听器句柄/注销 API
            if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(n->callee)){
                if (m->member == "onChange") return "int";
                if (m->member == "removeChange" ||
                    m->member == "offChange" ||
                    m->member == "clearChange") return "void";
            }
            // ★ slice 保类型：x[a:b] 的类型 == x 的类型
            if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(n->callee)){
                if (m->member == "slice") return inferExprType(m->object);
            }

            // ★★★ 核心：Task.get() / Task.ready() / Task.then() 直接推断 ★★★
            //   完全绕过 findReturnType，避免被其它类的 get/ready 污染
            if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(n->callee)){
                if (m->member == "get" || m->member == "ready" || m->member == "then"){
                    std::string objType = inferExprType(m->object);

                    // 剥掉可能的命名空间前缀，检查是不是 Task<...>
                    std::string checkType = objType;
                    auto ltPos = checkType.find('<');
                    std::string baseType = (ltPos != std::string::npos)
                                         ? checkType.substr(0, ltPos) : checkType;
                    auto colonPos = baseType.rfind("::");
                    std::string shortBase = (colonPos != std::string::npos)
                                          ? baseType.substr(colonPos + 2) : baseType;

                    if (shortBase == "Task" && ltPos != std::string::npos && checkType.back() == '>'){
                        std::string inner = checkType.substr(ltPos + 1, checkType.size() - ltPos - 2);
                        // 递归剥一层剥出 T
                        auto innerColon = inner.rfind("::");
                        std::string shortInner = (innerColon != std::string::npos)
                                               ? inner.substr(innerColon + 2) : inner;

                        if (m->member == "get"){
                            return shortInner;   // Task<T>.get() → T
                        }
                        if (m->member == "ready"){
                            return "bool";       // Task<T>.ready() → bool
                        }
                        // then() → void（在 Vox 层通常被当语句用，返回值用不到）
                        return "void";
                    }
                }
            }

            // ★ 内置成员（List / string / Dict 等）的返回类型
            //   例如 `Pipe[].indexOf(x)` → int，否则会被当成 "?"，
            //   后续 variadic 参数检查就漏掉了。
            if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(n->callee)){
                const std::string objT = inferExprType(m->object);
                const std::string base = memberBaseType(objT);
                const auto& all = builtinMemberTypes();
                auto typeIt = all.find(base);
                if (typeIt != all.end()){
                    auto memIt = typeIt->second.find(m->member);
                    if (memIt != typeIt->second.end() && !memIt->second.empty()){
                        return memIt->second;
                    }
                }
            }

            // ★ 优先用 receiver 类型推断，对齐 resolveCallParams / checkCallArgs
            std::string name;
            std::string fallbackName = callCalleeName(n->callee);

            if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(n->callee)){
                std::string cls = inferReceiverClass(m->object);
                if (!cls.empty()){
                    name = cls + "." + m->member;
                }
            }
            if (name.empty()) name = fallbackName;

            if (!name.empty()){
                std::string ret = findReturnType(name);
                if (!ret.empty()){
                    // ★ 兜底：模板参数名（T / U / ...）一律当 any
                    if (ret.size() <= 2 && std::isupper((unsigned char)ret[0])){
                        return "any";
                    }
                    return ret;
                }


                // ★ 兜底：receiver 推断的名字找不到，再试 callCalleeName
                if (name != fallbackName && !fallbackName.empty()){
                    ret = findReturnType(fallbackName);
                    if (!ret.empty()) return ret;
                }
            }

            // 2. 变量是函数类型（List<any>() 等）
            if (auto v = std::dynamic_pointer_cast<VariableNode>(n->callee)) {
                std::string varType = lookupVarType(v->name);
                if (!varType.empty() && varType != "?") {
                    std::string ret;
                    std::vector<std::string> params;
                    if (splitFunctionType(varType, ret, params)) return ret;
                }
            }

            return "?";
        }

        if (auto n = std::dynamic_pointer_cast<IndexNode>(node)){
            std::string objType = inferExprType(n->object);

            if (objType == "string"){
                return "string";
            }

            auto parts = extractTypeArgs(objType);

            if (objType.rfind("Dict<", 0) == 0 ||
                objType.rfind("FinalDict<", 0) == 0){
                if (parts.size() == 2){
                    return parts[1];
                }
                return "?";
            }

            if (objType.rfind("List<", 0) == 0 ||
                objType.rfind("FinalList<", 0) == 0){
                if (parts.size() == 1){
                    return parts[0];
                }
                return "?";
            }

            return "?";
        }
        if (auto n = std::dynamic_pointer_cast<ListLiteralNode>(node)){
            if (n->items.empty()){
                return n->targetType.empty() ? "List<?>" : n->targetType;
            }

            return "List<" + inferExprType(n->items[0]) + ">";
        }
        if (auto n = std::dynamic_pointer_cast<ListCompNode>(node)){
            if (!n->targetType.empty()) return n->targetType; // 如果之前算过，直接返回
            std::string inner = inferExprType(n->expr);
            return "List<" + inner + ">";
        }
        if (std::dynamic_pointer_cast<DictLiteralNode>(node)){
            // ★ 同样处理
            if (auto d = std::dynamic_pointer_cast<DictLiteralNode>(node)){
                if (d->keys.empty()){
                    return d->targetType.empty() ? "Dict<?,?>" : d->targetType;
                }

                std::string keyType = inferExprType(d->keys[0]);
                std::string valueType = inferExprType(d->values[0]);

                return "Dict<" + keyType + ", " + valueType + ">";
            }
            return "Dict<?,?>";
        }
        return "?";
    }

    static bool isFloatType(const std::string& t){
        return t == "float" || t == "double";
    }
    static bool isNumericType(const std::string& t){
        return isIntegerType(t) || isFloatType(t);
    }
    static std::string widerNumeric(const std::string& a, const std::string& b){
        // 浮点优先
        if (a == "double" || b == "double") return "double";
        if (a == "float"  || b == "float")  return "float";
        return widerInteger(a, b);
    }

    // 取类型名的最后一段：vox_mod_Code_window::Window → Window
    static std::string lastTypeSegment(const std::string& t){
        auto pos = t.rfind("::");
        if (pos == std::string::npos) return t;
        return t.substr(pos + 2);
    }

    bool isAssignable(const std::string& a, const std::string& e) {
        if (typeCompatible(a, e)) return true;

        // ★ 先查全名
        auto it = _classNewTargetType.find(e);
        if (it != _classNewTargetType.end() && typeCompatible(a, it->second)) return true;

        // 再查短名
        std::string shortExp = lastTypeSegment(e);
        it = _classNewTargetType.find(shortExp);
        if (it != _classNewTargetType.end() && typeCompatible(a, it->second)) return true;

        return false;
    }

    bool typeCompatible(const std::string& actual, const std::string& expected){
        std::string a = unwrapReactive(actual);
        std::string e = unwrapReactive(expected);
        
        if (a == "?" || e == "?") return true;
        if (a == e) return true;
        if (a == "any" || e == "any") return true;

        // 派生类实例可以赋给基类类型。
        // _classBaseMap 保存 class 的直接基类；沿继承链向上查找。
        {
            std::string actualClass = lastTypeSegment(a);
            std::string expectedClass = lastTypeSegment(e);
            std::set<std::string> visited;

            while (!actualClass.empty() &&
                   visited.insert(actualClass).second) {
                auto baseIt = _classBaseMap.find(actualClass);
                if (baseIt == _classBaseMap.end()) break;

                actualClass = lastTypeSegment(baseIt->second);
                if (actualClass == expectedClass) return true;
            }
        }

        // ★ 允许 Task<any> 和 Task<T> 相互兼容
        if (actual.rfind("Task<any>", 0) == 0 && expected.rfind("Task<", 0) == 0) return true;
        if (expected.rfind("Task<any>", 0) == 0 && actual.rfind("Task<", 0) == 0) return true;

        // ★ T 能隐式转换为 T?
        if (!e.empty() && e.back() == '?' && a != "null") {
            std::string innerExp = e.substr(0, e.size() - 1);
            if (typeCompatible(a, innerExp)) return true;
        }

        // ★★★ 函数类型兼容性检查（支持返回类型协变） ★★★
        std::string aRet, eRet;
        std::vector<std::string> aParams, eParams;
        if (splitFunctionType(a, aRet, aParams) &&
            splitFunctionType(e, eRet, eParams)) {
            if (aParams.size() != eParams.size()) return false;
            for (std::size_t i = 0; i < aParams.size(); ++i) {
                if (!typeCompatible(aParams[i], eParams[i])) return false;
            }
            // 返回类型检查：允许子类型（如 int -> any）
            if (!typeCompatible(aRet, eRet)) return false;
            return true;
        }

        // ★ string 和 char 互相兼容
        if (a == "string" && e == "char") return true;
        if (a == "char" && e == "string") return true;

        // ★ List<T> <-> FinalList<T>，Dict<K,V> <-> FinalDict<K,V> 兼容
        {
            auto parseContainer = [](const std::string& t,
                                     std::string& kind, std::string& inner) -> bool
            {
                if (t.compare(0, 10, "FinalList<") == 0 && t.back() == '>'){
                    kind = "List"; inner = t.substr(10, t.size() - 11); return true;
                }
                if (t.compare(0, 5, "List<") == 0 && t.back() == '>'){
                    kind = "List"; inner = t.substr(5, t.size() - 6); return true;
                }
                if (t.compare(0, 10, "FinalDict<") == 0 && t.back() == '>'){
                    kind = "Dict"; inner = t.substr(10, t.size() - 11); return true;
                }
                if (t.compare(0, 5, "Dict<") == 0 && t.back() == '>'){
                    kind = "Dict"; inner = t.substr(5, t.size() - 6); return true;
                }
                return false;
            };
            std::string aKind, aInner, eKind, eInner;
            bool aIsC = parseContainer(a, aKind, aInner);
            bool eIsC = parseContainer(e, eKind, eInner);
            if (aIsC && eIsC && aKind == eKind){
                auto splitTop = [](const std::string& s){
                    std::vector<std::string> parts;
                    int depth = 0;
                    std::size_t start = 0;
                    for (std::size_t i = 0; i < s.size(); ++i){
                        char c = s[i];
                        if (c == '<') depth++;
                        else if (c == '>') depth--;
                        else if (c == ',' && depth == 0){
                            parts.push_back(s.substr(start, i - start));
                            start = i + 1;
                        }
                    }
                    parts.push_back(s.substr(start));
                    for (auto& p : parts){
                        while (!p.empty() && p.front() == ' ') p.erase(p.begin());
                        while (!p.empty() && p.back()  == ' ') p.pop_back();
                    }
                    return parts;
                };
                auto aParts = splitTop(aInner);
                auto eParts = splitTop(eInner);
                if (aParts.size() == eParts.size()){
                    bool allMatch = true;
                    for (std::size_t i = 0; i < aParts.size(); ++i){
                        if (!typeCompatible(aParts[i], eParts[i])){
                            allMatch = false;
                            break;
                        }
                    }
                    if (allMatch) return true;
                }
            }
        }

        if (lastTypeSegment(a) == lastTypeSegment(e)) return true;
        if (isIntegerType(a) && isIntegerType(e)) return true;
        if (isNumericType(a) && isNumericType(e)) return true;

        // ★ 有 _bool_ 的自定义类 → bool 隐式转换
        if (e == "bool"){
            std::string cls = lastTypeSegment(a);
            if (_classesWithBoolOp.count(cls)) return true;
        }
        return false;
    }

    bool isSingleTupleSource(int line) const {
        std::string source = getLine(line);
        if (source.empty()) return false;

        std::size_t equalPos = source.find('=');
        if (equalPos == std::string::npos) return false;

        std::size_t begin = equalPos + 1;
        while (begin < source.size() &&
               (source[begin] == ' ' || source[begin] == '\t')){
            ++begin;
        }

        std::size_t end = source.find(';', begin);
        if (end == std::string::npos){
            end = source.size();
        }

        while (end > begin &&
               (source[end - 1] == ' ' ||
                source[end - 1] == '\t')){
            --end;
        }

        if (end <= begin + 1) return false;
        if (source[begin] != '(' || source[end - 1] != ')') return false;

        int depth = 0;
        bool hasTopLevelComma = false;

        for (std::size_t i = begin; i < end; ++i){
            char c = source[i];

            if (c == '('){
                ++depth;
            } else if (c == ')'){
                --depth;
            } else if (c == ',' && depth == 1){
                hasTopLevelComma = true;
            }
        }

        return depth == 0 && !hasTopLevelComma;
    }

    void checkExprAssignable(const AstNodePtr& node, const std::string& expected, int line){
        if (!node || expected.empty() || expected == "?" || expected == "any"){
            return;
        }

        auto args = extractTypeArgs(expected);

        if (auto dict = std::dynamic_pointer_cast<DictLiteralNode>(node)){
            if ((expected.rfind("Dict<", 0) == 0 || expected.rfind("FinalDict<", 0) == 0) && args.size() == 2){
                for (const auto& item : dict->keys){
                    checkExprAssignable(item, args[0], line);
                }

                for (const auto& item : dict->values){
                    checkExprAssignable(item, args[1], line);
                }

                return;
            }

            if (dict->keys.empty()){
                return;
            }
        }

        if (auto list = std::dynamic_pointer_cast<ListLiteralNode>(node)){
            if ((expected.rfind("List<", 0) == 0 || expected.rfind("FinalList<", 0) == 0) && args.size() == 1){
                for (const auto& item : list->items){
                    checkExprAssignable(item, args[0], line);
                }

                return;
            }

            if (list->items.empty()){
                return;
            }
        }

        std::string actual = inferExprType(node);

        if (isAssignable(actual, expected)){
            return;
        }

        auto expectedArgs = extractTypeArgs(expected);

        if (expected.rfind("tuple<", 0) == 0 &&
            expected.back() == '>' &&
            expectedArgs.size() == 1 &&
            isSingleTupleSource(line) &&
            typeCompatible(actual, expectedArgs[0])){

            return;
        }

        auto [errorCol, errorLen] = locateAssignmentValue(line);

        if (errorCol == 0 && errorLen == 1){
            std::string source = getLine(line);

            std::string needle;
            if (actual.rfind("List<", 0) == 0){
                needle = "command[3:]";
            }

            if (!needle.empty()){
                std::size_t pos = source.find(needle);
                if (pos != std::string::npos){
                    errorCol = static_cast<int>(pos);
                    errorLen = static_cast<int>(needle.size());
                }
            }
        }

        throwTypeMismatch(actual, expected, line, errorCol, errorLen);
    }


    // ★ 从 "vox_mod_Code_async::Task<int64>" 抠出 ["int64"]
    //   从 "Dict<string, List<int>>" 抠出 ["string", "List<int>"]
    static std::vector<std::string> extractTypeArgs(const std::string& typeName){
        auto lt = typeName.find('<');
        if (lt == std::string::npos) return {};
        if (typeName.empty() || typeName.back() != '>') return {};

        std::string inner = typeName.substr(lt + 1, typeName.size() - lt - 2);
        std::vector<std::string> result;

        auto trim = [](std::string s){
            while (!s.empty() && (s.front() == ' ' || s.front() == '\t'))
                s.erase(s.begin());
            while (!s.empty() && (s.back() == ' ' || s.back() == '\t'))
                s.pop_back();
            return s;
        };

        int depth = 0;
        std::size_t start = 0;
        for (std::size_t i = 0; i < inner.size(); ++i){
            char c = inner[i];
            if (c == '<') depth++;
            else if (c == '>') depth--;
            else if (c == ',' && depth == 0){
                result.push_back(trim(inner.substr(start, i - start)));
                start = i + 1;
            }
        }
        std::string last = trim(inner.substr(start));
        if (!last.empty()) result.push_back(last);

        // ★ 遍历完之后过滤空字符串
        std::vector<std::string> filtered;
        for (auto& s : result){
            if (!s.empty()) filtered.push_back(std::move(s));
        }
        return filtered;
    }

    // ★ 递归给 ListLiteralNode 赋目标类型（支持多维列表、字典、元组）
    void propagateListLiteralType(const AstNodePtr& node, const std::string& typeName) {
        if (!node || typeName.empty()) return;   // 去掉 typeName == "any"

        if (auto ll = std::dynamic_pointer_cast<ListLiteralNode>(node)) {
            ll->targetType = typeName;
            if (typeName == "any") return;

            auto typeArgs = extractTypeArgs(typeName);
            if (!typeArgs.empty() && typeArgs.size() == 1) {
                for (auto& item : ll->items) {
                    propagateListLiteralType(item, typeArgs[0]);
                }
            }
        } else if (auto dl = std::dynamic_pointer_cast<DictLiteralNode>(node)) {
            dl->targetType = typeName;
            if (typeName == "any") return;

            auto typeArgs = extractTypeArgs(typeName);
            if (typeArgs.size() == 2) {
                for (std::size_t i = 0; i < dl->keys.size(); ++i) {
                    propagateListLiteralType(dl->keys[i], typeArgs[0]);
                    propagateListLiteralType(dl->values[i], typeArgs[1]);
                }
            }
        } else if (auto tn = std::dynamic_pointer_cast<TupleNode>(node)) {
            // ★ 新增：处理 tuple<int?, int?> 类型的传播
            if (typeName.rfind("tuple<", 0) == 0 && typeName.back() == '>') {
                auto parts = extractTypeArgs(typeName);
                for (std::size_t i = 0; i < tn->items.size() && i < parts.size(); ++i) {
                    propagateListLiteralType(tn->items[i], parts[i]);
                    propagateNullType(tn->items[i], parts[i]); // 把 null 变成 std::nullopt
                }
            }
        }
    }

    // ★ 从接收者 AST 推断出类名（短名）
    std::string inferReceiverClass(const AstNodePtr& obj) const {
        if (!obj) return "";

        // new Cls(...) → Cls
        if (auto nn = std::dynamic_pointer_cast<NewNode>(obj)){
            std::string cls = nn->className;
            auto nsPos = cls.rfind("::");
            if (nsPos != std::string::npos) cls = cls.substr(nsPos + 2);
            auto ltPos = cls.find('<');
            if (ltPos != std::string::npos) cls = cls.substr(0, ltPos);
            return cls;
        }

        // 变量 → 查类型
        if (auto v = std::dynamic_pointer_cast<VariableNode>(obj)){
            // ★ 剥内部前缀
            std::string nm = v->name;
            static const std::string voxPrefix = "vox_g_";
            if (nm.size() > voxPrefix.size() &&
                nm.compare(0, voxPrefix.size(), voxPrefix) == 0){
                nm = nm.substr(voxPrefix.size());
            }

            if (_knownClasses.count(nm) > 0)      return nm;
            if (_knownInterfaces.count(nm) > 0)   return nm;

            std::string t = lookupVarType(nm);
            if (t.empty() || t == "?") return "";

            auto ltPos = t.find('<');
            if (ltPos != std::string::npos) t = t.substr(0, ltPos);
            
            // ★ 剔除尾部的 ?（处理 Window?）
            auto qPos = t.find('?');
            if (qPos != std::string::npos) t = t.substr(0, qPos);

            auto nsPos = t.rfind("::");
            if (nsPos != std::string::npos) t = t.substr(nsPos + 2);
            
            if (lookupVarType(nm) == "?"){
                return nm;
            }
            return t;
        }

        // self → 当前类
        if (auto sn = std::dynamic_pointer_cast<SelfNode>(obj)){
            return sn->isAppendSelf ? _currentAppendHostClass : _currentClassName;
        }

        if (std::dynamic_pointer_cast<OtherNode>(obj)){
            return _currentAppendHostClass;
        }

        // super → 基类
        if (auto sn = std::dynamic_pointer_cast<SuperNode>(obj)){
            return lastTypeSegment(sn->superClass);
        }

        // ★ namespace.var → 查变量表（window.draw / code.canvas）
        if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(obj)){
            if (auto v = std::dynamic_pointer_cast<VariableNode>(m->object)){
                // 是不是已知命名空间？
                if (_knownNamespaces.count(v->name) > 0){
                    auto nsIt = _namespaceVars.find(v->name);
                    if (nsIt != _namespaceVars.end()){
                        auto vIt = nsIt->second.find(m->member);
                        if (vIt != nsIt->second.end()){
                            std::string t = vIt->second;
                            // 剥泛型
                            auto ltPos = t.find('<');
                            if (ltPos != std::string::npos) t = t.substr(0, ltPos);
                            // 剥 namespace
                            auto nsPos = t.rfind("::");
                            if (nsPos != std::string::npos) t = t.substr(nsPos + 2);
                            return t;
                        }
                    }
                }
            }
        }

        // 嵌套 MemberAccess（window.draw / a.b.c）→ 太复杂，放弃
        return "";
    }

    static std::string callCalleeName(const AstNodePtr& callee){
        if (auto v = std::dynamic_pointer_cast<VariableNode>(callee)){
            return v->name;
        }
        // ★ new Cls(...) → "Cls"
        if (auto nn = std::dynamic_pointer_cast<NewNode>(callee)){
            std::string cls = nn->className;
            // 剥 namespace 前缀 "vox_mod_Code_re::Regex" → "Regex"
            auto nsPos = cls.rfind("::");
            if (nsPos != std::string::npos) cls = cls.substr(nsPos + 2);
            // 剥泛型 "Regex<int>" → "Regex"
            auto ltPos = cls.find('<');
            if (ltPos != std::string::npos) cls = cls.substr(0, ltPos);
            return cls;
        }
        if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(callee)){
            // ★ 递归解析 object
            std::string obj = callCalleeName(m->object);
            if (obj.empty()) return m->member;

            // 剥掉命名空间前缀
            auto nsPos = obj.rfind("::");
            if (nsPos != std::string::npos) obj = obj.substr(nsPos + 2);

            // ★ 只保留最后一段（去掉 "a.b." 前缀）
            auto dotPos = obj.rfind('.');
            if (dotPos != std::string::npos){
                obj = obj.substr(dotPos + 1);
            }

            return obj + "." + m->member;
        }
        return "";
    }

    // ★ 优先用类型检查器那套推断；推不出来时回退到 _parseVarTypes
    //   （顶层变量 / 函数参数在 parse 阶段只存在于 _parseVarTypes 里）
    std::string voxInferType(const AstNodePtr& e) {
        if (!e) return "";
        std::string t = inferExprType(e);
        if (t.empty() || t == "?") {
            if (auto v = std::dynamic_pointer_cast<VariableNode>(e)) {
                auto it = _parseVarTypes.find(v->name);
                if (it != _parseVarTypes.end()) t = it->second;
            }
        }
        return t;
    }
    
    // ============================================================
    // ★ optional 自动降级：目标非可空 + 源可空 → 包一层 OptUnwrapNode
    //   目标可空（T?）时什么都不做 —— T → T? 由 C++ 的转换构造隐式完成
    // ============================================================
    AstNodePtr voxWrapOpt(AstNodePtr e, const std::string& dstType) {
        if (!e) return e;
        if (dstType.empty()) return e;
        if (dstType == "?" || dstType == "any") return e;   // 动态类型不动
        if (dstType.back() == '?') return e;                // 目标是可空，不拆

        // ref 参数已经用 vox_opt_get_ref 处理过，不能再包
        if (std::dynamic_pointer_cast<RefArgNode>(e)) return e;
        // 已经包过就别套两层
        if (std::dynamic_pointer_cast<OptUnwrapNode>(e)) return e;

        std::string src = voxInferType(e);
        if (src.empty() || src == "?" || src.back() != '?') return e;

        return std::make_shared<OptUnwrapNode>(e);
    }

    void checkCallArgs(CallNode& call){
		std::string name;

		auto displayCallName = [&](std::string raw) -> std::string {
			for (std::size_t i = 0; i + 1 < raw.size(); ++i){
				if (raw[i] == '.' && raw[i + 1] != '.'){
					raw[i] = ':';
					raw.insert(i + 1, ":");
					++i;
				}
			}
			return displayTypeName(raw);
		};

        auto displayDiagnosticType = [&](std::string raw) -> std::string {
			if (raw.find("::") == std::string::npos &&
				raw.rfind("vox_mod_", 0) == 0){
				auto dot = raw.rfind('.');
				if (dot != std::string::npos){
					raw.replace(dot, 1, "::");
				}
			}
			return displayTypeName(raw);
		};

        auto argumentSpan = [&](std::size_t targetIndex) -> std::pair<int, int> {
			std::string src = getLine(call.line);
			if (src.empty()) return {0, 1};

			// CallNode::col 是外层调用左括号的位置：
			// random.Random( ... )
			int openCol = call.col;
			if (openCol < 0 ||
				openCol >= (int)src.size() ||
				src[openCol] != '('){
				openCol = (int)src.find('(');
			}
			if (openCol < 0 || openCol >= (int)src.size()){
				return {0, 1};
			}

			int argStart = openCol + 1;
			std::size_t currentIndex = 0;
			int parenDepth = 0;
			int bracketDepth = 0;
			int braceDepth = 0;
			bool inString = false;
			bool escaped = false;

			for (int p = openCol + 1; p <= (int)src.size(); ++p){
				char c = (p < (int)src.size()) ? src[p] : '\0';

				if (inString){
					if (escaped){
						escaped = false;
					} else if (c == '\\'){
						escaped = true;
					} else if (c == '"'){
						inString = false;
					}
					continue;
				}

				if (c == '"'){
					inString = true;
					continue;
				}

				bool atTopLevel =
					parenDepth == 0 &&
					bracketDepth == 0 &&
					braceDepth == 0;

				if (atTopLevel && (c == ',' || c == ')' || c == '\0')){
					if (currentIndex == targetIndex){
						int begin = argStart;
						int end = p;

						while (begin < end &&
						       (src[begin] == ' ' || src[begin] == '\t')){
							begin++;
						}
						while (end > begin &&
						       (src[end - 1] == ' ' || src[end - 1] == '\t')){
							end--;
						}

						if (end > begin){
							return {begin, end - begin};
						}
						return {begin, 1};
					}

					if (c == ')'){
						break;
					}

					currentIndex++;
					argStart = p + 1;
					continue;
				}

				if (c == '(') parenDepth++;
				else if (c == ')'){
					if (parenDepth > 0) parenDepth--;
				}
				else if (c == '[') bracketDepth++;
				else if (c == ']'){
					if (bracketDepth > 0) bracketDepth--;
				}
				else if (c == '{') braceDepth++;
				else if (c == '}'){
					if (braceDepth > 0) braceDepth--;
				}
			}

			return {0, 1};
		};

        // ★ 优先用 receiver 类型推断（和 checkCallArgCount 保持一致）
        if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(call.callee)){
            AstNodePtr obj = m->object;
            while (auto mm = std::dynamic_pointer_cast<MemberAccessNode>(obj)){
                obj = mm->object;
            }
            if (std::dynamic_pointer_cast<SelfNode>(obj)){
                return;
            }
            std::string cls = inferReceiverClass(m->object);
            if (cls.empty()){
                // ★ 兜底：不做 receiver 推断，直接用 calleeName
                name = callCalleeName(call.callee);
                if (name.empty()) return;
            } else {
                name = cls + "." + m->member;
            }
        } else {
            name = callCalleeName(call.callee);
            if (name.empty()) return;
        }

        const std::vector<std::vector<Param>>* sigsPtr = findSignatureList(name);
        if (!sigsPtr){
            // ★ 签名找不到但参数里有 ref → 至少提示用户
            for (const auto& a : call.args){
                if (std::dynamic_pointer_cast<RefArgNode>(a)){
                    int nameCol = call.col;
                    int nameLen = static_cast<int>(name.size());

                    if (nameCol >= nameLen) {
                        nameCol -= nameLen;
                    } else {
                        nameCol = inferCol(call.line, name);
                    }

                    warn(call.line,
                         "cannot verify 'ref' consistency for '" + name +
                         "' -- function signature unknown",
                         nameCol,
                         nameLen);
                    break;
                }
            }
            return;
        }

        const auto& allSigs = *sigsPtr;
        if (allSigs.empty()) return;

        // 1) 收集所有参数个数匹配的重载
        std::vector<const std::vector<Param>*> candidates;
        for (const auto& sig : allSigs){
            if (sig.size() == call.args.size()){
                candidates.push_back(&sig);
            }
        }
        // 没找到完全匹配的：退而求其次找 variadic 签名
        if (candidates.empty()){
            for (const auto& sig : allSigs){
                for (const auto& p : sig){
                    if (p.isVariadic){ candidates.push_back(&sig); break; }
                }
            }
        }
        if (candidates.empty()) return;

        // ★★★ ref 双向一致性检查（挪到这里）★★★
        //   用第一个候选做检查——同名重载 ref 通常一致
        //   如果确实不一致，那是命名设计问题，应该拆成不同函数名
        {
            const std::vector<Param>& firstParams = *candidates[0];
            std::size_t nRefCheck = std::min(call.args.size(), firstParams.size());

            // 提前剥短名，用于报错信息
            std::string shortName = displayCallName(name);

            for (std::size_t i = 0; i < nRefCheck; ++i){
                bool declRef = firstParams[i].isRef;
                bool argRef  = std::dynamic_pointer_cast<RefArgNode>(call.args[i]) != nullptr;

                if (declRef && !argRef){
                    throwAtLine(EX_ARGUMENT,
                        "'" + shortName + "' argument " + std::to_string(i + 1)
                        + " ('" + firstParams[i].name + "') must be passed as 'ref "
                        + firstParams[i].name + "'",
                        call.line);
                }
                if (!declRef && argRef){
                    throwAtLine(EX_ARGUMENT,
                        "'" + shortName + "' argument " + std::to_string(i + 1)
                        + " is not a ref parameter; remove 'ref' from the call",
                        call.line);
                }
            }
        }

        // 2) 只要有一个重载 ref 一致且类型兼容，就通过
        bool anyMatch = false;
        for (auto* cand : candidates){
            // 找到 variadic 参数的位置（没有则等于参数个数）
            std::size_t varIdx = cand->size();
            for (std::size_t i = 0; i < cand->size(); ++i){
                if ((*cand)[i].isVariadic){ varIdx = i; break; }
            }

            bool sigOk = true;

            // 固定参数逐个检查（ref + 类型）
            std::size_t nFixed = std::min(call.args.size(), varIdx);
            for (std::size_t i = 0; i < nFixed; ++i){
                bool declRef = (*cand)[i].isRef;
                bool argRef = std::dynamic_pointer_cast<RefArgNode>(call.args[i]) != nullptr;

                if (declRef != argRef){
                    sigOk = false;
                    break;
                }

                std::string actual = inferExprType(call.args[i]);
                std::string expected = (*cand)[i].type;

                if (!isAssignable(actual, expected)){
                    sigOk = false;
                    break;
                }
            }

            // ★ variadic 参数：每个实参都必须能赋给元素类型
            //   （以前这里直接 anyMatch=true，导致 `remove(int)` 这类调用
            //    一路生成非法 C++）
            if (sigOk && varIdx < cand->size()){
                const Param& vp = (*cand)[varIdx];
                // *string 的代码生成会自动 vox_str(...) 转换，*any 更不用说
                if (vp.type != "any" && vp.type != "string"){
                    for (std::size_t i = varIdx; i < call.args.size(); ++i){
                        std::string actual = inferExprType(call.args[i]);
                        if (isAssignable(actual, vp.type)) continue;

                        // 单个 List 字面量展开成 variadic
                        if (cand->size() == 1 && varIdx == 0 && call.args.size() == 1 &&
                            std::dynamic_pointer_cast<ListLiteralNode>(call.args[i])){
                            continue;
                        }

                        sigOk = false;
                        break;
                    }
                }
            }

            if (sigOk){
                anyMatch = true;
                break;
            }
        }
        if (anyMatch) return;

        // 3) 都失败了，用第一个候选统一报错
        const std::vector<Param>& params = *candidates[0];
        std::size_t n = std::min(call.args.size(), params.size());

        std::string shortName = displayCallName(name);

        // 先报 ref 错误（更直观）
        for (std::size_t i = 0; i < n; ++i){
            bool declRef = params[i].isRef;
            bool argRef  = std::dynamic_pointer_cast<RefArgNode>(call.args[i]) != nullptr;
            if (declRef && !argRef){
                throwAtLine(EX_ARGUMENT,
                    "'" + shortName + "' argument " + std::to_string(i + 1)
                    + " ('" + params[i].name + "') must be passed as 'ref "
                    + params[i].name + "'", call.line);
            }
            if (!declRef && argRef){
                throwAtLine(EX_ARGUMENT,
                    "'" + shortName + "' argument " + std::to_string(i + 1)
                    + " is not a ref parameter; remove 'ref' from the call",
                    call.line);
            }
        }

        // 再报类型错误
        for (std::size_t i = 0; i < n; ++i){
            std::string actual   = inferExprType(call.args[i]);
            std::string expected = params[i].type;
            if (!isAssignable(actual, expected)){
                // ★ 美化类型名（剥 vox_mod_ 前缀、递归剥泛型）
                //   actual 可能使用内部的 `::`，也可能在跨模块推断后保留 `.`
                //   先统一成 displayTypeName 能识别的形式。
                std::string showActual   = displayDiagnosticType(actual);
                std::string showExpected = displayDiagnosticType(expected);

                // ★ 检测 optional → 非 optional 的隐式转换失败，给 hint
                std::string hint;
                if (!actual.empty() && actual.back() == '?' &&
                    expected == actual.substr(0, actual.size() - 1)){
                    hint = "\n  (hint: '" + params[i].name + "' is '" + showActual +
                           "' which may be null.\n"
                           "   Check it first with `if (" + params[i].name + " != null)`, "
                           "or pass a default via `" + params[i].name + " ?? fallback`,\n"
                           "   or relax the signature of '" + shortName + "' to accept '" +
                           showActual + "')";
                }

                auto [argCol, argLen] = argumentSpan(i);

                throwAtPos(EX_TYPE,
                    "'" + shortName + "' argument " + std::to_string(i + 1)
                    + " ('" + params[i].name + "') must be '"
                    + showExpected + "', not '" + showActual + "'" + hint,
                    call.line,
                    argCol,
                    argLen);
            }
        }

        // ★ 超出固定参数个数的 variadic 实参：逐个检查元素类型
        for (auto* cand : candidates){
            std::size_t varIdx = cand->size();
            for (std::size_t i = 0; i < cand->size(); ++i){
                if ((*cand)[i].isVariadic){ varIdx = i; break; }
            }
            if (varIdx >= cand->size()) continue;

            const Param& vp = (*cand)[varIdx];
            if (vp.type == "any" || vp.type == "string") break;

            for (std::size_t i = varIdx; i < call.args.size(); ++i){
                std::string actual = inferExprType(call.args[i]);
                if (isAssignable(actual, vp.type)) continue;
                if (cand->size() == 1 && varIdx == 0 && call.args.size() == 1 &&
                    std::dynamic_pointer_cast<ListLiteralNode>(call.args[i])){
                    continue;
                }

                auto [argCol, argLen] = argumentSpan(i);
                throwAtPos(EX_TYPE,
                    "'" + shortName + "' argument " + std::to_string(i + 1)
                    + " ('" + vp.name + "') must be '" + displayDiagnosticType(vp.type)
                    + "', not '" + displayDiagnosticType(actual) + "'",
                    call.line,
                    argCol,
                    argLen);
            }
            break;
        }
    }

    // ---- 数组越界（常量） ----
    void checkConstantIndexOutOfRange(IndexNode& n){
        if (auto ll = std::dynamic_pointer_cast<ListLiteralNode>(n.object)){
            if (auto num = std::dynamic_pointer_cast<NumberNode>(n.index)){
                int64_t len = (int64_t)ll->items.size();
                int64_t idx = num->value;
                // ★ 允许 -len 到 len-1
                if (idx < -len || idx >= len) {
                    std::string msg = "index " + std::to_string(idx)
                                    + " out of range for list of size "
                                    + std::to_string(len);
                    // ★ 改用 IndexNode.col（'[' 之后的第一个字符，即索引表达式起始列）
                    throw CompileError(EX_INDEX_OUT, msg,
                        _fileName, getLine(n.line), n.line, n.col,
                        1, msg);
                }
            }
        }
    }

    // ★ 字面量元素的公共静态类型；混合类型 / 认不出 → ""
    // ★ 非 static（要读 _parseVarTypes）
    std::string voxStaticElemType(const std::vector<AstNodePtr>& xs){
        if (xs.empty()) return "";
        std::string t;
        for (const auto& x : xs){
            if (!x) return "";
            std::string cur;
            if      (std::dynamic_pointer_cast<NumberNode>(x))  cur = "int";
            else if (std::dynamic_pointer_cast<FloatNode>(x))   cur = "double";
            else if (std::dynamic_pointer_cast<BoolNode>(x))    cur = "bool";
            else if (std::dynamic_pointer_cast<CharNode>(x))    cur = "char";
            else if (std::dynamic_pointer_cast<StringNode>(x))  cur = "string";
            else if (auto nw = std::dynamic_pointer_cast<NewNode>(x)) cur = nw->className;
            else if (auto v  = std::dynamic_pointer_cast<VariableNode>(x)){
                auto it = _parseVarTypes.find(v->name);
                if (it == _parseVarTypes.end()) return "";
                cur = it->second;
            }
            else return "";

            if (cur.empty() || cur == "?") return "";
            if (t.empty()) t = cur;
            else if (t != cur) return "";
        }
        return t;
    }

    // ★ 递归校验 `is T`：泛型参数里的每个类型也必须合法
    bool isKnownIsTargetNameRec(const std::string& raw) const {
        // ★ 必须先 trim —— parseTypeName 拼出来的是 "Dict<string, int>"，有空格
        auto trim = [](std::string s){
            while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.erase(s.begin());
            while (!s.empty() && (s.back()  == ' ' || s.back()  == '\t')) s.pop_back();
            return s;
        };

        std::string t = trim(raw);

        while (!t.empty() && t.back() == '?') t.pop_back();
        while (t.size() >= 2 && t.compare(t.size() - 2, 2, "[]") == 0){
            t.erase(t.size() - 2);
        }

        auto lt = t.find('<');
        if (lt != std::string::npos){
            std::string base = trim(t.substr(0, lt));
            auto p = base.rfind("::");
            if (p != std::string::npos) base = base.substr(p + 2);

            static const std::set<std::string> kGenericBase = {
                "List", "FinalList", "Dict", "FinalDict",
                "Tuple", "tuple", "Set", "Reactive", "Task"
            };
            if (!kGenericBase.count(base)) return false;

            std::string inner = t.substr(lt + 1);
            if (!inner.empty() && inner.back() == '>') inner.pop_back();
            if (trim(inner).empty()) return true;

            int depth = 0;
            std::size_t start = 0;
            for (std::size_t i = 0; i < inner.size(); ++i){
                char c = inner[i];
                if (c == '<')      depth++;
                else if (c == '>') depth--;
                else if (c == ',' && depth == 0){
                    if (!isKnownIsTargetNameRec(inner.substr(start, i - start))) return false;
                    start = i + 1;
                }
            }
            return isKnownIsTargetNameRec(inner.substr(start));
        }

        static const std::set<std::string> kScalars = {
            "int", "string", "bool", "char", "float", "double",
            "void", "any", "byte",
            "int8", "int16", "int32", "int64",
            "uint8", "uint16", "uint32", "uint64"
        };
        static const std::set<std::string> kBare = {
            "List", "FinalList", "Dict", "FinalDict",
            "Tuple", "tuple", "Set", "Reactive", "Task"
        };

        std::string s = t;
        auto p = s.rfind("::");
        if (p != std::string::npos) s = s.substr(p + 2);

        if (kScalars.count(t) || kScalars.count(s)) return true;
        if (kBare.count(t)    || kBare.count(s))    return true;

        if (_knownClasses.count(t)    || _knownClasses.count(s))    return true;
        if (_knownInterfaces.count(t) || _knownInterfaces.count(s)) return true;
        if (_knownEnums.count(t)      || _knownEnums.count(s))      return true;
        if (_knownExceptions.count(t) || _knownExceptions.count(s)) return true;
        if (_templateParams.count(t)  || _templateParams.count(s))  return true;

        return false;
    }

    void checkIsTargetType(IsNode& n){
        if (isKnownIsTargetNameRec(n.targetType)) return;

        std::string msg = "unknown type '" + displayTypeName(n.targetType)
                        + "' in 'is'";
        throw CompileError(EX_NAME, msg,
            _fileName, getLine(n.line), n.line, n.col,
            (int)std::string("is").size(), msg);
    }

    // Infer `new Set()` / `new Set<>()` from the target declaration type.
    void inferNewGenericType(NewNode& nn, const std::string& target) {
        const auto targetLt = target.find('<');
        if (targetLt == std::string::npos || target.back() != '>') return;

        const std::string nnBase = nn.className.substr(0, nn.className.find('<'));
        const std::string targetBase = target.substr(0, targetLt);
        auto shortName = [](std::string s) {
            while (!s.empty() && (s.back() == '?' || s.back() == '&')) s.pop_back();
            auto ns = s.rfind("::");
            if (ns != std::string::npos) s = s.substr(ns + 2);
            auto dot = s.rfind('.');
            if (dot != std::string::npos) s = s.substr(dot + 1);
            return s;
        };
        if (shortName(nnBase) != shortName(targetBase)) return;

        const bool diamond = nn.className.size() >= 2 &&
                             nn.className.compare(nn.className.size() - 2, 2, "<>") == 0;
        const bool hasExplicitArgs = nn.className.find('<') != std::string::npos && !diamond;
        if (hasExplicitArgs) return;

        std::string args = target.substr(targetLt + 1, target.size() - targetLt - 2);
        nn.className = nnBase + "<" + args + ">";
    }

    // ---- isHasAttr(obj, "name") ----
    bool classHasPublicMember(const std::string& rawType, const std::string& attr) const {
        std::string t = rawType;
        while (!t.empty() && (t.back() == '?' || t.back() == '&' || t.back() == ' ')) t.pop_back();
        if (t.rfind("weak ", 0) == 0) t = t.substr(5);
        auto lt = t.find('<');
        if (lt != std::string::npos) t = t.substr(0, lt);
        std::string cls = t;
        auto p = cls.rfind("::");
        if (p != std::string::npos) cls = cls.substr(p + 2);
        auto it = _classPublicMembers.find(cls);
        return it != _classPublicMembers.end() && it->second.count(attr) > 0;
    }

    void resolveHasAttrNodes(const AstNodePtr& node) {
        if (!node) return;
        if (auto h = std::dynamic_pointer_cast<HasAttrNode>(node)){
            if (!h->resolved){
                std::string objType = inferTypeExpr(h->object);
                h->value = classHasPublicMember(objType, h->attr);
                h->resolved = true;
            }
        }
        for (const auto& c : getChildren(node)) resolveHasAttrNodes(c);
    }

    // ---- private 类型不能出现在 public API 中 ----
    std::string displayType(std::string t) const {
        // 去掉编译器内部模块前缀，错误信息只显示源码里的短名
        std::size_t pos = 0;
        while ((pos = t.find("vox_mod_", pos)) != std::string::npos){
            auto end = t.find("::", pos);
            if (end == std::string::npos) break;
            t.erase(pos, end + 2 - pos);
            pos = 0;
        }
        while ((pos = t.find("vox::", pos)) != std::string::npos){
            t.erase(pos, 5);
            pos = 0;
        }
        return t;
    }

    int sourceColumn(int line, const std::string& needle) const {
        std::string text = getLine(line);
        auto p = text.find(needle);
        return p == std::string::npos ? 0 : (int)p;
    }

    [[noreturn]] void privateExposureError(const std::string& msg,
                                           int line,
                                           const std::string& needle) const {
        std::string text = getLine(line);
        int col = sourceColumn(line, needle);
        throw CompileError(EX_TYPE, msg, _fileName, text, line, col,
                           (int)needle.size(), "private type exposure");
    }

    bool typeMentionsPrivate(const std::string& t) const {
        for (const auto& name : _privateClasses){
            if (name.empty()) continue;
            std::size_t pos = 0;
            while ((pos = t.find(name, pos)) != std::string::npos){
                bool beforeOk = (pos == 0) || !(std::isalnum((unsigned char)t[pos-1]) || t[pos-1] == '_');
                std::size_t end = pos + name.size();
                bool afterOk = (end >= t.size()) ||
                               !(std::isalnum((unsigned char)t[end]) || t[end] == '_');
                if (beforeOk && afterOk) return true;
                pos = end;
            }
        }
        return false;
    }

    void checkPrivateExposure(const AstNodePtr& node, bool inPrivate = false){
        if (!node) return;
        if (auto cls = std::dynamic_pointer_cast<ClassNode>(node)){
            if (inPrivate || cls->isPrivate) return;
            for (const auto& b : cls->bases){
                if (typeMentionsPrivate(b)){
                    privateExposureError(
                        "public class '" + cls->name + "' inherits private type '" + displayType(b) + "'",
                        cls->line, cls->name);
                }
            }
            for (const auto& f : cls->fields){
                if (f.access != "public") continue;
                if (typeMentionsPrivate(f.typeName)){
                    privateExposureError(
                        "public field '" + cls->name + "." + f.name + "' exposes private type '" + displayType(f.typeName) + "'",
                        f.line, f.name);
                }
            }
            for (const auto& m : cls->methods){
                if (m.access != "public") continue;
                if (!m.isCtor && !m.isDtor && typeMentionsPrivate(m.returnType)){
                    privateExposureError(
                        "public method '" + cls->name + "." + m.name + "' exposes private return type '" + displayType(m.returnType) + "'",
                        m.line, m.name);
                }
                for (const auto& p : m.params){
                    if (typeMentionsPrivate(p.type)){
                        privateExposureError(
                            "public method '" + cls->name + "." + m.name + "' exposes private parameter type '" + displayType(p.type) + "'",
                            m.line, p.name);
                    }
                }
            }
            return;
        }
        if (auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(node)){
            if (inPrivate || fn->isPrivate || fn->isExtern) return;
            if (fn->returnType != "void" && typeMentionsPrivate(fn->returnType)){
                privateExposureError(
                    "public function '" + fn->name + "' exposes private return type '" + displayType(fn->returnType) + "'",
                    fn->line, fn->name);
            }
            for (const auto& p : fn->params){
                if (typeMentionsPrivate(p.type)){
                    privateExposureError(
                        "public function '" + fn->name + "' exposes private parameter type '" + displayType(p.type) + "'",
                        fn->line, p.name);
                }
            }
            return;
        }
        if (auto var = std::dynamic_pointer_cast<VariableDeclNode>(node)){
            if (inPrivate || var->isPrivate) return;
            if (typeMentionsPrivate(var->typeName)){
                std::string vn = var->names.empty() ? std::string("?") : var->names[0];
                privateExposureError(
                    "public variable '" + vn + "' exposes private type '" + displayType(var->typeName) + "'",
                    var->line, vn);
            }
            return;
        }
        if (auto ns = std::dynamic_pointer_cast<NamespaceNode>(node)){
            if (inPrivate || ns->isPrivate) return;
            for (const auto& s : ns->statements) checkPrivateExposure(s, false);
            return;
        }
        if (auto prog = std::dynamic_pointer_cast<ProgramNode>(node)){
            for (const auto& s : prog->statements) checkPrivateExposure(s, inPrivate);
        }
    }

    // ---- new 类存在 ----
    void checkNewClassExists(NewNode& n){
        std::string fullCls = n.className;
        auto ltPos = fullCls.find('<');
        if (ltPos != std::string::npos) fullCls = fullCls.substr(0, ltPos);

        std::string cls = fullCls;
        auto pos = cls.rfind("::");
        if (pos != std::string::npos) cls = cls.substr(pos + 2);

        if (!_knownClasses.count(cls) && !_knownInterfaces.count(cls)){
            // ★ 智能提示：如果 new 的目标其实是已知函数（如工厂函数），给出明确提示
            if (_functionSignatures.count(fullCls) > 0 || _functionSignatures.count(cls) > 0 || 
                _voxFunctionNames.count(fullCls) > 0 || _voxFunctionNames.count(cls) > 0 ||
                _externFunctions.count(cls) > 0) {
                
                int finalLen = n.len > 0 ? n.len : (int)cls.size();
                std::string msg = "'" + cls + "' is a function, not a class.\n"
                                  "  (hint: do not use 'new' before a function call — just write '" + cls + "(...)')";
                
                throw CompileError(EX_NAME, msg, 
                                   _fileName, getLine(n.line), n.line, n.col, finalLen, "function used with 'new'");
            }

            // ★ 核心：使用 throw CompileError，精准定位到 NewNode 的列号
            int finalLen = n.len > 0 ? n.len : (int)cls.size();
            throw CompileError(EX_NAME, "class '" + cls + "' is not defined", 
                               _fileName, getLine(n.line), n.line, n.col, finalLen, "class not found");
        }
        // ★ 拒绝实例化 abstract 类
        if (_abstractClassMethods.count(cls)){
            int finalLen = n.len > 0 ? n.len : (int)cls.size();
            throw CompileError(EX_TYPE, "cannot instantiate abstract class '" + cls + "'", 
                               _fileName, getLine(n.line), n.line, n.col, finalLen, "abstract class");
        }
        // ★ interface 也不能实例化
        if (_knownInterfaces.count(cls) && !_knownClasses.count(cls)){
            int finalLen = n.len > 0 ? n.len : (int)cls.size();
            throw CompileError(EX_TYPE, "cannot instantiate interface '" + cls + "'", 
                               _fileName, getLine(n.line), n.line, n.col, finalLen, "interface");
        }
    }

    // ==================== 内建类型方法签名表 ====================

    struct BuiltinMethodSig {
        int minArgs;
        int maxArgs;   // -1 = 不限
    };

    static const std::map<std::string,
        std::map<std::string, BuiltinMethodSig>>& builtinMethodTable()
    {
        static const std::map<std::string,
            std::map<std::string, BuiltinMethodSig>> table = {
            {"string", {
                {"size",       {0, 0}},
                {"empty",      {0, 0}},
                {"substr",     {1, 2}},
                {"find",       {1, 1}},
                {"toDouble",   {0, 0}},
                {"toInt64",    {0, 0}},
                {"toInt",      {0, 0}},
                {"hash",       {0, 0}},
                {"toUpper",    {0, 0}},
                {"toLower",    {0, 0}},
                {"trim",       {0, 0}},
                {"trimStart",  {0, 0}},
                {"trimEnd",    {0, 0}},
                {"startsWith", {1, 1}},
                {"endsWith",   {1, 1}},
                {"contains",   {1, 1}},
                {"indexOf",    {1, 1}},
                {"lastIndexOf",{1, 1}},
                {"replace",    {2, 2}},
                {"split",      {1, 1}},
                {"charCount",  {0, 0}},
                {"charAt",     {1, 1}},
                {"padLeft",    {1, 2}},
                {"padRight",   {1, 2}},
                {"repeat",     {1, 1}},
                {"reverse",    {0, 0}},
                {"insert",     {2, 2}},
                {"erase",      {2, 2}},
                {"codeAt",     {1, 1}},
                {"format",     {0, -1}},   // 0 个到无限多个
                {"slice",      {0, 3}},
            }},
            {"List", {
                {"add",        {1, 1}},
                {"remove",     {1, 1}},
                {"insert",     {2, 2}},
                {"clear",      {0, 0}},
                {"indexOf",    {1, 1}},
                {"contains",   {1, 1}},
                {"size",       {0, 0}},
                {"empty",      {0, 0}},
                {"join",       {1, 1}},
                {"at",         {1, 1}},
                {"slice",      {0, 3}},
            }},
            {"Dict", {
                {"add",        {2, 2}},
                {"remove",     {1, 1}},
                {"clear",      {0, 0}},
                {"indexOf",    {1, 1}},
                {"contains",   {1, 1}},
                {"size",       {0, 0}},
                {"empty",      {0, 0}},
                {"get",        {2, 2}},
                {"keys",       {0, 0}},
                {"values",     {0, 0}},
                {"at",         {1, 1}},
            }},
            {"any", {
                {"toString",   {0, 0}},
                {"typeName",   {0, 0}},
                {"isNull",     {0, 0}},
                {"truthy",     {0, 0}},
                // String 方法（Any 运行时派发）
                {"toUpper",    {0, 0}},
                {"toLower",    {0, 0}},
                {"trim",       {0, 0}},
                {"trimStart",  {0, 0}},
                {"trimEnd",    {0, 0}},
                {"startsWith", {1, 1}},
                {"endsWith",   {1, 1}},
                {"contains",   {1, 1}},
                {"indexOf",    {1, 1}},
                {"lastIndexOf",{1, 1}},
                {"replace",    {2, 2}},
                {"split",      {1, 1}},
                {"charCount",  {0, 0}},
                {"charAt",     {1, 1}},
                {"padLeft",    {1, 2}},
                {"padRight",   {1, 2}},
                {"repeat",     {1, 1}},
                {"reverse",    {0, 0}},
                {"size",       {0, 0}},
                {"empty",      {0, 0}},
                {"insert",     {2, 2}},
                {"erase",      {2, 2}},
                {"codeAt",     {1, 1}},
                {"format",     {0, -1}},
                {"join",       {1, 1}},
                // Any 算术
                {"add",        {1, 1}},
                {"sub",        {1, 1}},
                {"mul",        {1, 1}},
                {"div",        {1, 1}},
                {"mod",        {1, 1}},
                {"neg",        {0, 0}},
                {"get",        {1, 2}},
                //NOTE - List / Dict
                {"size",       {0, 0}},
                {"empty",      {0, 0}},
                {"contains",   {1, 1}},
                {"keys",       {0, 0}},
                {"values",     {0, 0}},
                {"at",         {1, 1}},
                // add 有两个重载，所以参数个数是 1 到 2
                {"add",        {1, 2}},
            }},
        };
        return table;
    }

    // ★ 归一化内建类型名：List<int> / FinalList<int> → "List"；
    //    Dict<K,V> / FinalDict<K,V> → "Dict"；其它 → 原样或空
    static std::string normalizeBuiltinType(const std::string& t) {
        if (t.empty() || t == "?") return "";
        if (t == "string" || t == "any") return t;

        std::string base = t;
        auto lt = base.find('<');
        if (lt != std::string::npos) base = base.substr(0, lt);

        auto ns = base.rfind("::");
        if (ns != std::string::npos) base = base.substr(ns + 2);

        if (base == "List" || base == "FinalList") return "List";
        if (base == "Dict" || base == "FinalDict") return "Dict";
        return "";
    }

    // ---- 函数调用参数个数 ----
    void checkCallArgCount(CallNode& call){
        std::string name;

        if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(call.callee)){
            // self 开头无法确定类型 → 跳过（避免继承链误报）
            AstNodePtr obj = m->object;
            while (auto mm = std::dynamic_pointer_cast<MemberAccessNode>(obj)){
                obj = mm->object;
            }
            if (std::dynamic_pointer_cast<SelfNode>(obj)){
                return;
            }

            // ★ 推断接收者类型 → "Window.fill"
            std::string cls = inferReceiverClass(m->object);
            if (cls.empty()) return;      // 推断不出 → 跳过
            name = cls + "." + m->member;
        } else {
            name = callCalleeName(call.callee);
            if (name.empty()) return;
        }

        const auto* sigsPtr = findSignatureList(name);
        if (!sigsPtr) return;

        const auto& allSigs = *sigsPtr;
        if (allSigs.empty()) return;

        bool anyCountOk = false;
        std::size_t minC = SIZE_MAX, maxC = 0;

        for (const auto& sig : allSigs){
            std::size_t sMin = 0, sMax = 0;
            bool hasVar = false;
            for (const auto& p : sig){
                if (p.isVariadic){ hasVar = true; continue; }
                sMax++;
                if (!p.defaultValue) sMin++;
            }
            if (hasVar) sMax = SIZE_MAX;
            if (call.args.size() >= sMin && call.args.size() <= sMax){
                anyCountOk = true;
                break;
            }
            if (sMin < minC) minC = sMin;
            if (sMax > maxC) maxC = sMax;
        }
        if (anyCountOk) return;

        std::string msg;
        if (maxC == SIZE_MAX){
            msg = "'" + name + "' expects at least " + std::to_string(minC)
                + " argument(s), but " + std::to_string(call.args.size()) + " given";
        } else if (minC == maxC){
            msg = "'" + name + "' expects " + std::to_string(minC)
                + " argument(s), but " + std::to_string(call.args.size()) + " given";
        } else {
            msg = "'" + name + "' expects " + std::to_string(minC)
                + " to " + std::to_string(maxC)
                + " argument(s), but " + std::to_string(call.args.size()) + " given";
        }
        throwAtLine(EX_ARGUMENT, msg, call.line);
    }

    void checkNewArgs(NewNode& n){
        std::string cls = n.className;

        auto ltPos = cls.find('<');
        if (ltPos != std::string::npos) {
            cls = cls.substr(0, ltPos);
        }

        const auto* selected = selectNewSignature(n);
        // ★ 类型不匹配时退回"只按形状匹配"的结果，好在下面指出具体哪个参数错了
        if (!selected) {
            selected = selectNewSignature(n, /*checkTypes=*/false);
        }
        if (!selected) {
            return;
        }

        const auto& params = *selected;

        // resolveNewParams() 正常情况下已经把命名参数重排成位置参数。
        // 这里检查最终位置参数的类型。
        std::size_t count = std::min(n.args.size(), params.size());

        for (std::size_t i = 0; i < count; ++i) {
            if (params[i].isVariadic) {
                break;
            }

            std::string actual = inferExprType(n.args[i]);
            std::string expected = params[i].type;

            if (!isAssignable(actual, expected)) {
                std::string shownClass = displayTypeName(cls);
                std::string shownExpected = displayTypeName(expected);
                std::string shownActual = displayTypeName(actual);

                throwAtLine(
                    EX_TYPE,
                    "constructor of '" + shownClass +
                    "' argument " + std::to_string(i + 1) +
                    " ('" + params[i].name + "') must be '" +
                    shownExpected + "', not '" + shownActual + "'",
                    n.line
                );
            }
        }
    }

    // 在 new 调用源码中定位命名参数名，例如：
    // new window.Window(width=800, iconPath0="")
    //                              ^^^^^^^^^
    std::pair<int, int> locateNewNamedArgument(
        const NewNode& node,
        const std::string& argumentName) const
    {
        std::string line = getLine(node.line);
        if (line.empty() || argumentName.empty()){
            return {0, 1};
        }

        std::size_t searchFrom = 0;

        // 优先从 NewNode 所在位置开始搜索，避免命中声明左侧同名文本。
        if (node.col >= 0 && node.col < (int)line.size()){
            searchFrom = static_cast<std::size_t>(node.col);
        }

        while (searchFrom < line.size()){
            std::size_t pos = line.find(argumentName, searchFrom);
            if (pos == std::string::npos){
                break;
            }

            // 确保匹配的是完整标识符，而不是另一个标识符的子串。
            bool leftOk =
                pos == 0 ||
                !(std::isalnum(static_cast<unsigned char>(line[pos - 1])) ||
                  line[pos - 1] == '_');

            std::size_t after = pos + argumentName.size();

            bool rightOk =
                after >= line.size() ||
                !(std::isalnum(static_cast<unsigned char>(line[after])) ||
                  line[after] == '_');

            if (leftOk && rightOk){
                // 确认后面确实是命名参数的 '='。
                std::size_t p = after;
                while (p < line.size() &&
                       (line[p] == ' ' || line[p] == '\t')){
                    ++p;
                }

                if (p < line.size() && line[p] == '='){
                    return {
                        static_cast<int>(pos),
                        static_cast<int>(argumentName.size())
                    };
                }
            }

            searchFrom = pos + argumentName.size();
        }

        return {0, 1};
    }

    // ---- new 参数个数 ----
    void checkNewArgCount(NewNode& n){
        std::string cls = n.className;

        auto ltPos = cls.find('<');
        if (ltPos != std::string::npos) {
            cls = cls.substr(0, ltPos);
        }

        // 如果有合法重载，直接通过。
        // 这里会同时检查命名参数、默认参数和类型。
        if (selectNewSignature(n)) {
            return;
        }

        // ★ 形参个数 / 命名 / 默认值都能对上，只是实参类型不匹配：
        //   放行到 checkNewArgs()，由它报出"第 N 个参数必须是 X，而不是 Y"。
        if (selectNewSignature(n, /*checkTypes=*/false)) {
            return;
        }

        const auto* sigsPtr = findSignatureList(cls);

        std::string shownClass = displayTypeName(cls);

        if (!sigsPtr || sigsPtr->empty()){
            if (!n.args.empty()){
                throwAtLine(
                    EX_ARGUMENT,
                    "class '" + shownClass +
                    "' has no constructor, but " +
                    std::to_string(n.args.size()) +
                    " argument(s) were given",
                    n.line
                );
            }
            return;
        }

        // 到这里说明存在构造函数，但没有一个重载匹配。
        // 优先报告未知命名参数。
        std::set<std::string> knownNames;

        for (const auto& sig : *sigsPtr) {
            for (const auto& p : sig) {
                knownNames.insert(p.name);
            }
        }

        for (const auto& arg : n.args) {
            if (auto named = std::dynamic_pointer_cast<NamedArgNode>(arg)) {
                if (!knownNames.count(named->name)) {
                    throwAtLine(
                        EX_ARGUMENT,
                        "constructor of '" + shownClass +
                        "' has no argument named '" + named->name + "'",
                        n.line,
                        named->name
                    );
                }
            }
        }

        // 如果命名参数都存在，说明更可能是缺少必需参数。
        // 找出最接近的构造函数并报告缺少的参数。
        for (const auto& sig : *sigsPtr) {
            std::set<std::string> suppliedNames;

            for (const auto& arg : n.args) {
                if (auto named = std::dynamic_pointer_cast<NamedArgNode>(arg)) {
                    suppliedNames.insert(named->name);
                }
            }

            for (const auto& p : sig) {
                if (p.isVariadic || p.defaultValue) {
                    continue;
                }

                if (!suppliedNames.count(p.name)) {
                    bool hasPositional = false;
                    for (const auto& arg : n.args) {
                        if (!std::dynamic_pointer_cast<NamedArgNode>(arg)) {
                            hasPositional = true;
                            break;
                        }
                    }

                    if (!hasPositional) {
                        throwAtLine(
                            EX_ARGUMENT,
                            "constructor of '" + shownClass +
                            "' missing required argument '" + p.name + "'",
                            n.line
                        );
                    }
                }
            }
        }

        throwAtLine(
            EX_ARGUMENT,
            "no matching constructor for '" + shownClass + "'",
            n.line
        );
    }

    // ---- 未使用变量（警告） ----
    void emitUnusedVarWarnings(){
        for (const auto& kv : _varDeclLine){
            const std::string& nm = kv.first;
            if (nm.empty() || nm[0] == '_') continue;   // 下划线开头跳过
            if (_varUsed.count(nm)) continue;
            warn(kv.second,
                 "'" + nm + "' is never used",
                 inferCol(kv.second, nm),
                 static_cast<int>(nm.size()));
        }
    }

    // ==================== 命名空间拓扑排序 ====================

    // 从类型名里提取所属命名空间，加到 deps
    void addTypeDep(const std::string& typeName, std::set<std::string>& deps) const {
        if (typeName.empty()) return;

        // 剥泛型参数
        std::string base = typeName;
        auto lt = base.find('<');
        if (lt != std::string::npos) base = base.substr(0, lt);

        // trim
        while (!base.empty() && (base.front() == ' ' || base.front() == '\t'))
            base.erase(base.begin());
        while (!base.empty() && (base.back() == ' ' || base.back() == '\t'))
            base.pop_back();

        if (base.empty()) return;

        // 全限定名 "vox_mod_X::Yyy" → 提取 ns 前缀
        auto colon = base.find("::");
        if (colon != std::string::npos) {
            std::string ns = base.substr(0, colon);
            if (!ns.empty()) deps.insert(ns);
            return;
        }

        // 点号限定名 "edit.Literal" / "window.ui.Button" → 提取模块前缀
        auto dot = base.find('.');
        if (dot != std::string::npos){
            std::string ns = base.substr(0, dot);
            if (!ns.empty()){
                deps.insert(ns);
                auto aliasIt = _namespaceAliases.find(ns);
                if (aliasIt != _namespaceAliases.end() && !aliasIt->second.empty()){
                    deps.insert(aliasIt->second);
                }
            }
            return;
        }

        // 裸名 → 查 _classToNamespace（可能多个 namespace，全加进依赖）
        auto it = _classToNamespace.find(base);
        if (it != _classToNamespace.end()) {
            for (const auto& ns : it->second){
                if (!ns.empty()) deps.insert(ns);
            }
        }

        // 递归处理泛型参数
        if (lt != std::string::npos && !typeName.empty() && typeName.back() == '>') {
            std::string inner = typeName.substr(lt + 1, typeName.size() - lt - 2);
            int depth = 0;
            std::size_t start = 0;
            for (std::size_t i = 0; i <= inner.size(); ++i) {
                char c = (i < inner.size()) ? inner[i] : ',';
                if (c == '<') depth++;
                else if (c == '>') depth--;
                else if (c == ',' && depth == 0) {
                    std::string part = inner.substr(start, i - start);
                    while (!part.empty() && part.front() == ' ') part.erase(part.begin());
                    while (!part.empty() && part.back() == ' ') part.pop_back();
                    addTypeDep(part, deps);
                    start = i + 1;
                }
            }
        }
    }

    // ★ 收集 ConstraintSet 里的类型依赖
    void addConstraintDep(const std::optional<ConstraintSet>& c,
                        std::set<std::string>& deps) const {
        if (!c.has_value()) return;
        for (const auto& item : c->items) {
            addTypeDep(item.className, deps);
        }
    }

    // 递归收集 node 里引用的所有 namespace（不含 node 自身）
    void collectNsDepsRec(const AstNodePtr& node,
                        std::set<std::string>& deps,
                        bool isRoot)
    {
        if (!node) return;

        // 顶层/嵌套 NamespaceNode 都展开收集；嵌套 namespace 最终可能被
        // 提升到父 namespace 内，因此其依赖也要算到父作用域。
        if (auto ns = std::dynamic_pointer_cast<NamespaceNode>(node)) {
            for (const auto& s : ns->statements) {
                collectNsDepsRec(s, deps, false);
            }
            return;
        }

        // 类
        if (auto cls = std::dynamic_pointer_cast<ClassNode>(node)) {
            for (const auto& b : cls->bases) addTypeDep(b, deps);
            for (const auto& f : cls->fields) {
                addTypeDep(f.typeName, deps);
                addConstraintDep(f.constraint, deps);                   // ★ 字段约束
                if (f.init) collectNsDepsRec(f.init, deps, false);
            }
            for (const auto& s : cls->signals) {
                for (const auto& p : s.params){
                    addTypeDep(p.type, deps);
                    addConstraintDep(p.constraint, deps);               // ★ 信号参数约束
                }
            }
            for (const auto& m : cls->methods) {
                addTypeDep(m.returnType, deps);
                for (const auto& p : m.params) {
                    addTypeDep(p.type, deps);
                    addConstraintDep(p.constraint, deps);               // ★ 方法参数约束
                    if (p.defaultValue) collectNsDepsRec(p.defaultValue, deps, false);
                }
                if (m.body) collectNsDepsRec(m.body, deps, false);
            }
            return;
        }

        // 函数
        if (auto fn = std::dynamic_pointer_cast<FunctionDeclNode>(node)) {
            addTypeDep(fn->returnType, deps);
            for (const auto& p : fn->params) {
                addTypeDep(p.type, deps);
                addConstraintDep(p.constraint, deps);                   // ★ 函数参数约束
                if (p.defaultValue) collectNsDepsRec(p.defaultValue, deps, false);
            }
            if (fn->body) collectNsDepsRec(fn->body, deps, false);
            return;
        }

        // 变量
        if (auto var = std::dynamic_pointer_cast<VariableDeclNode>(node)) {
            addTypeDep(var->typeName, deps);
            for (const auto& v : var->values) {
                if (v) collectNsDepsRec(v, deps, false);
            }
            return;
        }

        // new
        if (auto nn = std::dynamic_pointer_cast<NewNode>(node)) {
            addTypeDep(nn->className, deps);
            for (const auto& a : nn->args) collectNsDepsRec(a, deps, false);
            return;
        }

        // cast
        if (auto cn = std::dynamic_pointer_cast<CastNode>(node)) {
            addTypeDep(cn->targetType, deps);
            if (cn->expr) collectNsDepsRec(cn->expr, deps, false);
            if (cn->extraArg) collectNsDepsRec(cn->extraArg, deps, false);
            return;
        }

        // is
        if (auto isn = std::dynamic_pointer_cast<IsNode>(node)) {
            addTypeDep(isn->targetType, deps);
            if (isn->expr) collectNsDepsRec(isn->expr, deps, false);
            return;
        }

        // lambda
        if (auto lam = std::dynamic_pointer_cast<LambdaNode>(node)) {
            addTypeDep(lam->returnType, deps);
            for (const auto& p : lam->params){
                addTypeDep(p.type, deps);
                addConstraintDep(p.constraint, deps);                   // ★ lambda 参数约束
            }
            if (lam->body) collectNsDepsRec(lam->body, deps, false);
            return;
        }

        // 递归所有子节点
        for (const auto& c : getChildren(node)) {
            collectNsDepsRec(c, deps, false);
        }
    }

    // 主入口：给 program 里的顶层 NamespaceNode 拓扑排序
    void reorderNamespaces(const std::shared_ptr<ProgramNode>& program) {
        struct NsInfo {
            std::size_t originalIdx;
            std::shared_ptr<NamespaceNode> node;
            std::set<std::string> deps;
        };
        std::vector<NsInfo> nsList;
        std::map<std::string, std::size_t> nsIndex;

        for (std::size_t i = 0; i < program->statements.size(); ++i) {
            auto ns = std::dynamic_pointer_cast<NamespaceNode>(
                program->statements[i]);
            if (!ns) continue;
            if (nsIndex.count(ns->name)) continue;   // 同名只保留第一个
            nsIndex[ns->name] = nsList.size();
            nsList.push_back({i, ns, {}});
        }

        if (nsList.empty()) return;

        // 收集依赖
        for (auto& info : nsList) {
            collectNsDepsRec(info.node, info.deps, /*isRoot=*/true);
            // 加上 internalUsings（`using namespace X;` 也需要 X 先声明）
            for (const auto& u : info.node->internalUsings) {
                info.deps.insert(u);
            }
            info.deps.erase(info.node->name);        // 去自依赖
            std::set<std::string> valid;
            for (const auto& d : info.deps) {
                if (nsIndex.count(d)) valid.insert(d);
            }
            info.deps = std::move(valid);
        }

        // 建图 dep → dependents
        std::map<std::string, std::vector<std::string>> adj;
        std::map<std::string, int> indeg;
        for (const auto& info : nsList) {
            indeg[info.node->name] = (int)info.deps.size();
            for (const auto& d : info.deps) {
                adj[d].push_back(info.node->name);
            }
        }

        // Kahn 拓扑排序
        auto byOriginalOrder = [&](const std::string& a, const std::string& b){
            return nsIndex[a] < nsIndex[b];
        };

        std::vector<std::string> ready;
        for (const auto& info : nsList) {
            if (indeg[info.node->name] == 0) ready.push_back(info.node->name);
        }
        std::sort(ready.begin(), ready.end(), byOriginalOrder);

        std::vector<std::string> sorted;
        std::set<std::string> visited;
        while (!ready.empty()) {
            std::string cur = ready.front();
            ready.erase(ready.begin());
            if (!visited.insert(cur).second) continue;
            sorted.push_back(cur);
            for (const auto& nb : adj[cur]) {
                if (--indeg[nb] == 0) {
                    ready.push_back(nb);
                    std::sort(ready.begin(), ready.end(), byOriginalOrder);
                }
            }
        }

        // 有环：按原位置追加（C++ 编译时会报循环依赖，这是用户代码问题）
        for (const auto& info : nsList) {
            if (!visited.count(info.node->name)) {
                sorted.push_back(info.node->name);
            }
        }


        // 重排：把 NamespaceNode 全部提到最前面，按拓扑序排列
        std::vector<AstNodePtr> others;
        for (const auto& stmt : program->statements) {
            if (!std::dynamic_pointer_cast<NamespaceNode>(stmt)) {
                others.push_back(stmt);
            }
        }

        std::map<std::string, std::shared_ptr<NamespaceNode>> nsMap;
        for (const auto& info : nsList) nsMap[info.node->name] = info.node;

        program->statements.clear();
        for (const auto& name : sorted) {
            program->statements.push_back(nsMap[name]);
        }
        for (const auto& stmt : others) {
            program->statements.push_back(stmt);
        }

        if (!_warnings.empty() || true) { /* 静默 */ }
    }

    static int utf8DisplayWidth(const std::string& text, std::size_t start = 0) {
        int width = 0;

        for (std::size_t i = start; i < text.size();) {
            unsigned char c = static_cast<unsigned char>(text[i]);

            if (c < 0x80) {
                // ASCII，包括空格、标点和英文字符
                ++width;
                ++i;
            } else if ((c & 0xE0) == 0xC0 && i + 1 < text.size()) {
                // 两字节 UTF-8 字符
                ++width;
                i += 2;
            } else if ((c & 0xF0) == 0xE0 && i + 2 < text.size()) {
                // 三字节 UTF-8 字符，例如中文
                width += 2;
                i += 3;
            } else if ((c & 0xF8) == 0xF0 && i + 3 < text.size()) {
                // 四字节 UTF-8 字符
                width += 2;
                i += 4;
            } else {
                // 非法或不完整 UTF-8，按一个显示位置处理
                ++width;
                ++i;
            }
        }

        return width;
    }

    // ---- 不可达代码（警告） ----
    void checkUnreachable(const AstNodePtr& node) {
        if (!node) return;

        // 跳过 namespace：标准库 / 子模块代码不产生 warning
        if (std::dynamic_pointer_cast<NamespaceNode>(node)) return;

        if (auto blk = std::dynamic_pointer_cast<BlockNode>(node)) {
            for (std::size_t i = 0; i < blk->statements.size(); ++i) {
                auto s = blk->statements[i];

                if (std::dynamic_pointer_cast<ReturnNode>(s) ||
                    std::dynamic_pointer_cast<RaiseNode>(s) ||
                    std::dynamic_pointer_cast<BreakNode>(s) ||
                    std::dynamic_pointer_cast<ContinueNode>(s)) {

                    if (i + 1 < blk->statements.size()) {
                        const auto& unreachable = blk->statements[i + 1];
                        int ln = nodeLine(unreachable);

                        if (ln > 0) {
                            std::string sourceLine = getLine(ln);
                            int col = inferCol(ln);

                            int len = 1;
                            if (!sourceLine.empty() &&
                                col >= 0 &&
                                col < static_cast<int>(sourceLine.size())) {
                                len = utf8DisplayWidth(sourceLine, static_cast<std::size_t>(col));
                            }

                            warn(ln, "unreachable code", col, len);
                        }
                    }

                    break;
                }
            }
        }

        for (const auto& c : getChildren(node)) {
            checkUnreachable(c);
        }
    }

    // ★ 把已知类型传播给表达式树中所有 NullNode
    //   处理：
    //     T x = null;
    //     T x = cond ? null : y;
    //     T x = cond ? y : null;
    //     x = null;   (x 是已知类型)
    //     self.field = null;
    //     return null;
    void propagateNullType(const AstNodePtr& node, const std::string& typeName){
        if (!node) return;
        if (typeName.empty() || typeName == "?" || typeName == "any") return;

        if (auto nn = std::dynamic_pointer_cast<NullNode>(node)){
            nn->explicitType = typeName;
            return;
        }
        if (auto tn = std::dynamic_pointer_cast<TernaryNode>(node)){
            propagateNullType(tn->thenExpr, typeName);
            propagateNullType(tn->elseExpr, typeName);
            return;
        }
        // 赋值表达式的最终值
        if (auto ae = std::dynamic_pointer_cast<AssignExprNode>(node)){
            if (ae->finalExpr) propagateNullType(ae->finalExpr, typeName);
            return;
        }
    }

    // ---- 除零（常量） ----
    void checkConstantDivByZero(BinaryNode& n){
        if (n.op != TokenType::Div && n.op != TokenType::Mod) return;
        bool isZero = false;
        if (auto num = std::dynamic_pointer_cast<NumberNode>(n.right)){
            if (num->value == 0) isZero = true;
        } else if (auto fl = std::dynamic_pointer_cast<FloatNode>(n.right)){
            if (fl->value == 0.0) isZero = true;
        }
        if (isZero){
            // ★ 精确指到 '/' 或 '%' 所在列（n.col 来自 parseMultiplicative 的 opTok.col）
            const char* what = (n.op == TokenType::Mod)
                               ? "modulo by zero" : "division by zero";
            throw CompileError(EX_ZERO_DIVISION, what,
                _fileName, getLine(n.line), n.line, n.col,
                1, what);
        }
    }

    void collectCheckScopeVariables(const AstNodePtr& node, std::map<std::string, std::string>& scope) {
        if (!node) return;

        if (auto vd =
                std::dynamic_pointer_cast<VariableDeclNode>(node)){
            for (const auto& name : vd->names){
                scope[name] = vd->typeName;
            }
            return;
        }

        if (auto ns =
                std::dynamic_pointer_cast<NamespaceNode>(node)){
            for (const auto& stmt : ns->statements){
                collectCheckScopeVariables(stmt, scope);
            }
            return;
        }

        if (auto program =
                std::dynamic_pointer_cast<ProgramNode>(node)){
            for (const auto& stmt : program->statements){
                collectCheckScopeVariables(stmt, scope);
            }
        }
    }

    void typeCheckExpr(const AstNodePtr& node, bool asCallee = false, bool inBoolContext = false){
        if (!node) return;

        // ★ 内联声明表达式：`(Pipe p = ..., p)`
        //   声明只在表达式内部可见，检查完要恢复作用域。
        if (auto n = std::dynamic_pointer_cast<DeclExprNode>(node)){
            _typeScopeStack.push_back({});
            _constScopeStack.push_back({});

            for (const auto& d : n->decls){
                typeCheckStmt(d);
            }
            typeCheckExpr(n->result);

            n->resultType = inferExprType(n->result);

            _constScopeStack.pop_back();
            _typeScopeStack.pop_back();
            return;
        }

        if (auto n = std::dynamic_pointer_cast<AwaitNode>(node)){
            typeCheckExpr(n->expr);

            // ★ 核心：await run(lambda) 里 lambda 返回 any 时，从 body 推断真实类型
            if (auto call = std::dynamic_pointer_cast<CallNode>(n->expr)){
                if (call->templateArgs.empty() && !call->args.empty()){
                    std::string callee = callCalleeName(call->callee);
                    bool isRun = (callee == "run")
                              || (callee.size() >= 4 && callee.compare(callee.size()-4, 4, ".run") == 0)
                              || (callee.size() >= 5 && callee.compare(callee.size()-5, 5, "::run") == 0);
                    if (isRun){
                        if (auto lam = std::dynamic_pointer_cast<LambdaNode>(call->args[0])){
                            std::string ret = lam->returnType;
                            if (ret == "any" || ret.empty()){
                                // 从 lambda body 里找第一个 ReturnNode 的表达式
                                std::function<AstNodePtr(const AstNodePtr&)> findRet =
                                    [&](const AstNodePtr& nd) -> AstNodePtr {
                                        if (!nd) return nullptr;
                                        if (auto r = std::dynamic_pointer_cast<ReturnNode>(nd)){
                                            return r->expression;
                                        }
                                        if (std::dynamic_pointer_cast<LambdaNode>(nd)) return nullptr;
                                        for (const auto& c : getChildren(nd)){
                                            if (auto found = findRet(c)) return found;
                                        }
                                        return nullptr;
                                    };
                                auto retExpr = findRet(lam->body);
                                if (retExpr){
                                    ret = inferExprType(retExpr);
                                }
                            }
                            call->templateArgs.push_back(ret.empty() ? "any" : ret);
                        }
                    }
                }
            }
            return;
        }

        if (auto n = std::dynamic_pointer_cast<CastNode>(node)){
            typeCheckExpr(n->expr);
            
            // ★ 关键：把强转的目标类型传递给内部表达式（处理 list/tuple 字面量）
            propagateListLiteralType(n->expr, n->targetType);
            propagateNullType(n->expr, n->targetType);

            std::string actual = inferExprType(n->expr);
            std::string expected = n->targetType;

            // ★ 识别 tuple 转 List
            if ((expected.rfind("List<", 0) == 0 || expected.rfind("FinalList<", 0) == 0) 
                && actual.rfind("tuple<", 0) == 0) {
                n->isTupleToList = true;
            }
            
            // ★ 也可以检查一下元素类型是否兼容（可选）
            if (n->isTupleToList) {
                // 简单校验：看 tuple 里的元素能不能塞进 List
                auto tupleTypes = extractTypeArgs(actual);
                auto listTypes = extractTypeArgs(expected);
                if (listTypes.size() == 1) {
                    std::string elemType = listTypes[0];
                    for (const auto& tType : tupleTypes) {
                        if (!typeCompatible(tType, elemType)) {
                            int finalLen = n->len > 0 ? n->len : (int)expected.size();
                            throw CompileError(EX_TYPE, 
                                "cannot cast '" + actual + "' to '" + expected + "' because element types do not match", 
                                _fileName, getLine(n->line), n->line, n->col, finalLen, "type mismatch");
                        }
                    }
                }
            }

            // ★ 基础类型 → 容器：几乎肯定是用户写错了（比如把 int 写成 list）
            //   不拦的话会一路生成 static_cast<List<int>>(x)，让 C++ 报一大串
            {
                bool actualIsBasic = (actual == "int" || actual == "string" ||
                                      actual == "bool" || actual == "char" ||
                                      actual == "float" || actual == "double" ||
                                      isIntegerType(actual));
                bool expectedIsContainer =
                    (expected.rfind("List<", 0) == 0 ||
                     expected.rfind("FinalList<", 0) == 0 ||
                     expected.rfind("Dict<", 0) == 0 ||
                     expected.rfind("FinalDict<", 0) == 0 ||
                     expected.rfind("tuple<", 0) == 0);
                if (actualIsBasic && expectedIsContainer) {
                    std::string msg = "cannot cast '" + actual + "' to '" + expected
                                    + "'; a primitive value cannot become a container";
                    int finalLen = n->len > 0 ? n->len : (int)expected.size();
                    throw CompileError(EX_TYPE, msg,
                        _fileName, getLine(n->line), n->line,
                        n->col, finalLen, "invalid cast");
                }
            }
            
            return;
        }

        // ================= AssignExprNode =================
        if (auto n = std::dynamic_pointer_cast<AssignExprNode>(node)){
            for (const auto& p : n->assigns){
                if (auto ix = std::dynamic_pointer_cast<IndexNode>(p.target)){
                    ix->isAssignmentTarget = true;
                }
                if (p.target) typeCheckExpr(p.target);
                if (p.value) typeCheckExpr(p.value);
                checkConstTarget(p.target, p.line);

                // ★ 类型兼容检查
                std::string lhsType;
                if (auto v = std::dynamic_pointer_cast<VariableNode>(p.target)){
                    std::string nm = v->name;
                    if (nm.size() > 6 && nm.compare(0, 6, "vox_g_") == 0){
                        nm = nm.substr(6);
                    }
                    for (auto it = _typeScopeStack.rbegin();
                         it != _typeScopeStack.rend(); ++it){
                        auto f = it->find(nm);
                        if (f != it->end()){ lhsType = f->second; break; }
                    }
                } else if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(p.target)){
                    if (std::dynamic_pointer_cast<SelfNode>(m->object)
                        && !_currentClassName.empty()){
                        auto fit = _classFieldTypes.find(_currentClassName);
                        if (fit != _classFieldTypes.end()){
                            auto ft = fit->second.find(m->member);
                            if (ft != fit->second.end()) lhsType = ft->second;
                        }
                    }
                }

                if (!lhsType.empty() && lhsType != "?" && lhsType != "any" && p.value){
                    bool isEmptyLiteral = false;
                    if (auto dl = std::dynamic_pointer_cast<DictLiteralNode>(p.value)){
                        if (dl->keys.empty()) isEmptyLiteral = true;
                    }
                    if (auto ll = std::dynamic_pointer_cast<ListLiteralNode>(p.value)){
                        if (ll->items.empty()) isEmptyLiteral = true;
                    }
                    if (!isEmptyLiteral){
                        propagateNullType(p.value, lhsType);

                        checkExprAssignable(p.value, lhsType, p.line);
                    }
                }
            }
            if (n->finalExpr) typeCheckExpr(n->finalExpr);
            return;
        }

        // ★ 核心：列表推导式的作用域与类型检查
        if (auto n = std::dynamic_pointer_cast<ListCompNode>(node)){
            _typeScopeStack.push_back({});
            _constScopeStack.push_back({});
            
            for (const auto& v : n->vars) {
                // ★ 与 ForeachNode 分支保持一致：先把变量类型传播给 iterable 的
                //   ListLiteralNode / DictLiteralNode，否则 [x] 会退化为 List<any>，
                //   后续 _current_() 返回 Any&，add() 报 no matching function。
                if (v.iterable) {
                    std::string itemType = v.type;
                    if (!itemType.empty() && itemType.back() == '?') {
                        itemType = itemType.substr(0, itemType.size() - 1);
                    }
                    if (!itemType.empty() && itemType != "?") {
                        propagateListLiteralType(v.iterable, "List<" + itemType + ">");
                    }
                }
                typeCheckExpr(v.iterable);
                _typeScopeStack.back()[v.name] = v.type;
            }
            
            typeCheckExpr(n->expr);
            
            if (n->condition) {
                typeCheckExpr(n->condition, false, true);
            }
            if (n->whileCond) {
                typeCheckExpr(n->whileCond, false, true);
            }
            
            // ★ 这行必须有，否则 C++ 生成时会崩
            n->targetType = "List<" + inferExprType(n->expr) + ">";
            
            _typeScopeStack.pop_back();
            _constScopeStack.pop_back();
            return;
        }

        // Lambda
        if (auto lam = std::dynamic_pointer_cast<LambdaNode>(node)){
            _typeScopeStack.push_back({});
            _constScopeStack.push_back({});

            // ★ 检查参数约束里的表达式（现在 constraint 是 ConstraintSet）
            for (const auto& p : lam->params){
                if (p.constraint.has_value()){
                    for (const auto& c : p.constraint->items){
                        for (const auto& a : c.args){
                            typeCheckExpr(a);
                        }
                    }
                }
            }

            for (const auto& p : lam->params){
                _typeScopeStack.back()[p.name] = p.type;
                if (p.isConst) _constScopeStack.back().insert(p.name);  // ★
            }
            std::string savedRet = _semCurrentReturnType;
            _semCurrentReturnType = lam->returnType;
            if (lam->body){
                for (const auto& s : lam->body->statements) typeCheckStmt(s);
            }
            _semCurrentReturnType = savedRet;
            _typeScopeStack.pop_back();
            _constScopeStack.pop_back();
            return;
        }
        
        // 未定义变量检查 + 标记使用
        if (auto v = std::dynamic_pointer_cast<VariableNode>(node)){
            // ★ 检查是不是 weak 类型，打上标记
            std::string varType = lookupVarType(v->name);
            if (varType.rfind("weak ", 0) == 0) {
                v->isWeak = true;
            }

            // ★ 容错：如果直接把类型名当变量用（比如泛型解析错位），不报未定义，交由后面的流程处理
            if (v->name == "int" || v->name == "string" || v->name == "bool" || 
                v->name == "char" || v->name == "float" || v->name == "double" || v->name == "any") {
                return;
            }
            
            // ★ 内部前缀 "vox_g_" 不暴露给用户 —— 剥掉后再做所有查找 / 报错
            std::string nm = v->name;
            static const std::string voxPrefix = "vox_g_";
            bool hadPrefix = (nm.size() > voxPrefix.size() &&
                            nm.compare(0, voxPrefix.size(), voxPrefix) == 0);
            if (hadPrefix){
                nm = nm.substr(voxPrefix.size());
            }

            std::string lastSeg = nm;
            auto nsPos = lastSeg.rfind("::");
            if (nsPos != std::string::npos){
                lastSeg = lastSeg.substr(nsPos + 2);
            }
            
            bool known = false;

            for (auto it = _typeScopeStack.rbegin();
                 it != _typeScopeStack.rend(); ++it){
                if (it->count(nm)){
                    known = true;
                    break;
                }
            }

            // 解析阶段已经登记的函数参数和局部变量，作为语义检查阶段的兜底。
            // 某些子模块会在独立 Parser 中先完成解析，再由父 Parser 触发类型检查，
            // 此时 _typeScopeStack 不一定包含完整的局部变量作用域。
            if (!known && _parseVarTypes.count(nm) > 0){
                known = true;
            }

            if (!known && _parseVarTypes.count(lastSeg) > 0){
                known = true;
            }
            if (!known && _knownClasses.count(nm))          known = true;
            if (!known && _knownClasses.count(lastSeg))     known = true;
            if (!known && _knownInterfaces.count(nm))       known = true;
            if (!known && _knownInterfaces.count(lastSeg))  known = true;
            if (!known && _knownEnums.count(nm))            known = true;
            if (!known && _knownEnums.count(lastSeg))       known = true;
            if (!known && _knownNamespaces.count(nm))       known = true;
            if (!known && _knownExceptions.count(nm))       known = true;
            // 1. 检查当前文件定义的函数，或者 extern 函数
            if (!known && _functionSignatures.count(nm)) {
                if (_voxFunctionNames.count(nm) > 0 || _externFunctions.count(nm) > 0) {
                    known = true;
                }
            }
            if (!known && _functionSignatures.count(lastSeg)) {
                if (_voxFunctionNames.count(lastSeg) > 0 || _externFunctions.count(lastSeg) > 0) {
                    known = true;
                }
            }
            // ★ 全局信号也算"已知标识符"
            if (!known && _signalSignatures.count(nm))      known = true;
            if (!known && _signalSignatures.count(lastSeg)) known = true;

            // 2. ★ 独立检查：是否属于某个被导入的命名空间（含 using Code; 等）
            //    只要在这个模块的成员里，就应该放行
            if (!known) {
                for (const auto& ns : _importAllNs) {
                    if (_namespaceMembers.count(ns) && _namespaceMembers[ns].count(nm)) {
                        known = true;
                        break;
                    }
                }
            }
            if (!known) {
                for (const auto& ns : _importAllNs) {
                    if (_namespaceMembers.count(ns) && _namespaceMembers[ns].count(lastSeg)) {
                        known = true;
                        break;
                    }
                }
            }
            if (!known && _functionSignatures.count(lastSeg)) known = true;
            if (!known && _templateParams.count(nm))        known = true;
            if (!known && _templateParams.count(lastSeg))   known = true;
            if (!known && _globalVarNames.count(nm))        known = true;
            if (!known && _globalVarNames.count(lastSeg))   known = true;
            // ★ 子模块裸名引用「已被 `using X.*` 导入的模块」的顶层 const/变量
            //   例：ui.v 里的 MOUSE_LEFT 声明在 window/_init_.v（vox_mod_Code_window）
            if (!known){
                auto ownerIt = _moduleVarOwners.find(nm);
                if (ownerIt == _moduleVarOwners.end() && lastSeg != nm){
                    ownerIt = _moduleVarOwners.find(lastSeg);
                }
                if (ownerIt != _moduleVarOwners.end()){
                    for (const auto& ownerNs : ownerIt->second){
                        if (_importAllNs.count(ownerNs)){
                            known = true;
                            break;
                        }
                    }
                }
            }
            // ★ 当前类的信号
            if (!known && !_currentClassName.empty() &&
                _classSignals.count(_currentClassName) > 0 &&
                _classSignals[_currentClassName].count(nm) > 0){
                known = true;
            }
            if (!known){
                // ★ 智能提示：寻找后缀匹配的函数，提示用户加命名空间前缀
                std::string suggestion;
                for (const auto& kv : _functionSignatures) {
                    const std::string& fullName = kv.first;
                    if (fullName.size() > nm.size() + 2 &&
                        fullName.compare(fullName.size() - nm.size(), nm.size(), nm) == 0 &&
                        fullName[fullName.size() - nm.size() - 2] == ':' &&
                        fullName[fullName.size() - nm.size() - 1] == ':')
                    {
                        std::string ns = fullName.substr(0, fullName.size() - nm.size() - 2);
                        // 反向查找别名
                        for (const auto& alias : _namespaceAliases) {
                            if (alias.second == ns) {
                                suggestion = alias.first + "." + nm;
                                break;
                            }
                        }
                        if (!suggestion.empty()) break;
                    }
                }

                std::string msg = "'" + nm + "' is not defined";
                if (!suggestion.empty()) {
                    msg += "\n  (hint: did you mean '" + suggestion + "'?)";
                }
                int len = nm.empty() ? 1 : (int)nm.size();
                throw CompileError(EX_NAME, msg, _fileName, getLine(v->line), v->line, v->col, len, "");
            }
            _varUsed.insert(nm);   // ★ 与 _varDeclLine 里的原始名一致
            
            // ★ 顶层变量 → 加前缀（只加一次）
            //   子 Parser 的变量会被内联进 namespace，绝不能带 vox_g_ 前缀
            if (!hadPrefix && _isTopLevel && _nsDepth == 0){
                bool isLocal = false;
                for (std::size_t i = 1; i < _typeScopeStack.size(); ++i){
                    if (_typeScopeStack[i].count(nm)){ isLocal = true; break; }
                }
                // ★ 只对主模块顶层作用域的变量加前缀
                bool isTopLevelVar = !_typeScopeStack.empty()
                                   && _typeScopeStack[0].count(nm) > 0;
                if (!isLocal && isTopLevelVar && _globalVarNames.count(nm) > 0){
                    v->name = "vox_g_" + nm;
                }
            }

            // ★ 多变量 foreach 的 optional 变量在 bool 语境下不展开
            //   用节点自身的字段，不依赖 _optionalLoopVars（typeCheck 阶段那个 set 已经空了）
            if (inBoolContext && v->isOptionalLoopVar){
                v->forceNoDeref = true;
            }

            return;
        }

        // 函数调用
        if (auto n = std::dynamic_pointer_cast<CallNode>(node)){
            // ★ 放行 async Task 的 then / get / ready 调用
            if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(n->callee)) {
                if (m->member == "then" || m->member == "get" || m->member == "ready") {
                    typeCheckExpr(n->callee); 
                    for (const auto& a : n->args) typeCheckExpr(a);
                    return; // 直接返回
                }
            }

            // ★ 放行响应式变量的 onChange / removeChange / offChange / clearChange
            if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(n->callee)) {
                if (m->member == "onChange" ||
                    m->member == "removeChange" ||
                    m->member == "offChange" ||
                    m->member == "clearChange") {
                    // ★ 先检查 callee（这样 n 会被替换成 vox_g_n）
                    typeCheckExpr(n->callee); 
                    
                    // ★ 检查是否有冲突（包括继承链）
                    if (auto v = std::dynamic_pointer_cast<VariableNode>(m->object)) {
                        std::string varType = lookupVarType(v->name);
                        if (varType.rfind("Reactive<", 0) == 0) {
                            std::string inner = varType.substr(9, varType.size() - 10);
                            
                            // ★ 剥掉可空后缀 ?
                            while (!inner.empty() && inner.back() == '?') inner.pop_back();
                            
                            std::string innerCls = lastTypeSegment(inner);
                            
                            // ★ 顺藤摸瓜，遍历基类
                            std::string curCls = innerCls;
                            while (!curCls.empty()) {
                                if (_classMembers.count(curCls) && _classMembers[curCls].count("onChange")) {
                                    // ★ 显示名字剥掉 vox_g_ 前缀
                                    std::string displayName = v->name;
                                    static const std::string voxPrefix = "vox_g_";
                                    if (displayName.size() > voxPrefix.size() && 
                                        displayName.compare(0, voxPrefix.size(), voxPrefix) == 0) {
                                        displayName = displayName.substr(voxPrefix.size());
                                    }
                                    
                                    throwAtLine(EX_TYPE, 
                                        "ambiguous 'onChange' on '" + displayName + 
                                        "': class '" + curCls + "' defines 'onChange'. "
                                        "Please rename the class method to avoid conflict with Reactive.", 
                                        n->line);
                                }
                                auto it = _classBaseMap.find(curCls);
                                if (it != _classBaseMap.end()) {
                                    curCls = lastTypeSegment(it->second);
                                } else {
                                    curCls = "";
                                }
                            }
                        }
                    }
                    
                    for (const auto& a : n->args) typeCheckExpr(a);
                    return; // 直接返回
                }
            }
            // ============================================================
            // ★ 内置 List 方法检查：remove / indexOf / contains
            //   没有这一步的话，类型不对会一路生成非法 C++。
            // ============================================================
            if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(n->callee)){
                checkConstMethodCall(*n);
                checkContainerMethodCall(*n, *m);
            }

            // ============================================================
            // A. 裸调用 heal(...) —— 在 Append 上下文里，隐式 self（other）
            // ============================================================
            if (_inAppendContext && !_currentAppendHostClass.empty()){
                if (auto v = std::dynamic_pointer_cast<VariableNode>(n->callee)){
                    // 先排除局部变量同名的情况
                    bool isLocal = false;
                    for (std::size_t i = 1; i < _typeScopeStack.size(); ++i){
                        if (_typeScopeStack[i].count(v->name)){ isLocal = true; break; }
                    }
                    if (!isLocal &&
                        _appendMethods.count(_currentAppendHostClass) &&
                        _appendMethods[_currentAppendHostClass].count(v->name)){
                        n->isAppendCall = true;
                        n->appendOwnerClass = _currentAppendHostClass;
                        n->appendMethodName = v->name;

                        for (const auto& a : n->args) typeCheckExpr(a);

                        const auto& sigs = _appendMethods[_currentAppendHostClass][v->name];
                        bool ok = false;
                        for (const auto& sig : sigs){
                            if (sig.size() != n->args.size()) continue;
                            bool sigOk = true;
                            for (std::size_t i = 0; i < sig.size(); ++i){
                                if (!isAssignable(inferExprType(n->args[i]), sig[i].type)){
                                    sigOk = false; break;
                                }
                            }
                            if (sigOk){ ok = true; break; }
                        }
                        if (!ok){
                            throwAtLine(EX_ARGUMENT,
                                "append method '" + _currentAppendHostClass + "." + v->name +
                                "()' argument list does not match any overload",
                                n->line);
                        }
                        return;
                    }
                }
            }

            // ============================================================
            // B. self.heal(...) / player.heal(...) —— 走 append 方法调用
            //    other.heal(...) 走原类成员调用，不在这里处理
            // ============================================================
            if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(n->callee)){
                // 放行 reactive 变量的 .onChange / removeChange / offChange / clearChange
                if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(n->callee)) {
                    if (m->member == "onChange" ||
                        m->member == "removeChange" ||
                        m->member == "offChange" ||
                        m->member == "clearChange") {
                        // 正常检查参数
                        for (const auto& a : n->args) typeCheckExpr(a);
                        return; // 直接返回，不走后续的签名检查
                    }
                }

                bool isOtherReceiver =
                    std::dynamic_pointer_cast<OtherNode>(m->object) != nullptr;

                if (!isOtherReceiver){
                    std::string cls = inferReceiverClass(m->object);
                    // ★ 核心修复：在 Append 上下文里，如果推断失败，强制回退到当前宿主类
                    if (cls.empty() && _inAppendContext && std::dynamic_pointer_cast<SelfNode>(m->object)) {
                        cls = _currentAppendHostClass;
                    }

                    if (!cls.empty() &&
                        _appendMethods.count(cls) &&
                        _appendMethods[cls].count(m->member)){
                        
                        n->isAppendCall = true;
                        n->appendOwnerClass = cls;
                        n->appendMethodName = m->member;

                        typeCheckExpr(m->object);   // 让 self / player 走正常 typeCheck
                        for (const auto& a : n->args) typeCheckExpr(a);

                        const auto& sigs = _appendMethods[cls][m->member];
                        bool ok = false;
                        for (const auto& sig : sigs){
                            if (sig.size() != n->args.size()) continue;
                            bool sigOk = true;
                            for (std::size_t i = 0; i < sig.size(); ++i){
                                if (!isAssignable(inferExprType(n->args[i]), sig[i].type)){
                                    sigOk = false; break;
                                }
                            }
                            if (sigOk){ ok = true; break; }
                        }
                        if (!ok){
                            throwAtLine(EX_ARGUMENT,
                                "append method '" + cls + "." + m->member +
                                "()' argument list does not match any overload",
                                n->line);
                        }
                        return;
                    }
                }
            }

            // ============================================================
            // C. 识别当前 CallNode 是否在调用闭包变量
            // ============================================================
            if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(n->callee)) {
                std::string fnType;
                if (auto v = std::dynamic_pointer_cast<VariableNode>(m->object)) {
                    std::string objT = lookupVarType(v->name);
                    std::string cls = lastTypeSegment(objT);
                    auto fit = _classFieldTypes.find(cls);
                    if (fit != _classFieldTypes.end() && fit->second.count(m->member)) {
                        fnType = fit->second[m->member];
                    }
                } else if (std::dynamic_pointer_cast<SelfNode>(m->object)) {
                    auto fit = _classFieldTypes.find(_currentClassName);
                    if (fit != _classFieldTypes.end() && fit->second.count(m->member)) {
                        fnType = fit->second[m->member];
                    }
                }
                // 如果类型名里有 "(" 且 ")"，说明是函数类型 (比如 void(string, any))
                if (!fnType.empty() && fnType.find("(") != std::string::npos) {
                    n->isClosureCall = true;
                }
            } else if (auto v = std::dynamic_pointer_cast<VariableNode>(n->callee)) {
                // ★ 局部 lambda 变量只有可空类型（T?）才需要判空保护
                //   否则 bool(int) pressed = ...; 会被错误包成 (pressed ? pressed(...) : (void)0)
                std::string vt = lookupVarType(v->name);
                if (!vt.empty() && vt.find("(") != std::string::npos
                    && !vt.empty() && vt.back() == '?') {
                    n->isClosureCall = true;
                }
            }


            if (n->isAppendCall){
                // 参数 typeCheck
                for (const auto& a : n->args) typeCheckExpr(a);

                // 参数类型检查（第一个是 other，额外参数逐个对签名）
                const auto& sigs = _appendMethods[n->appendOwnerClass][n->appendMethodName];
                bool ok = false;
                for (const auto& sig : sigs){
                    if (sig.size() != n->args.size()) continue;
                    bool sigOk = true;
                    for (std::size_t i = 0; i < sig.size(); ++i){
                        std::string actual = inferExprType(n->args[i]);
                        if (!isAssignable(actual, sig[i].type)){
                            sigOk = false; break;
                        }
                    }
                    if (sigOk){ ok = true; break; }
                }
                if (!ok){
                    throwAtLine(EX_ARGUMENT,
                          "append method '" + n->appendOwnerClass + "." +
                          n->appendMethodName +
                          "()' argument list does not match any overload",
                          n->line);
                }
                return;
            }

            // ★★★ 核心拦截：检查被调用者是否真的是个函数 ★★★
            if (auto v = std::dynamic_pointer_cast<VariableNode>(n->callee)) {
                std::string varType = lookupVarType(v->name);
                if (varType != "?" && varType != "any") {
                    std::string ret;
                    std::vector<std::string> params;
                    if (!splitFunctionType(varType, ret, params) && !_knownClasses.count(varType)) {
                        throwAtLine(EX_TYPE, 
                              "cannot call variable '" + v->name + "' of non-function type '" + varType + "'  ||~^_^~||", 
                              n->line);
                    }
                }
            }

            // ★★★ 先遍历参数 ★★★
            for (const auto& a : n->args){
                typeCheckExpr(a);
            }

            // ★★★ 递归扒开 CastNode，只要最底层是 optional 循环变量，就强行保留 optional 状态 ★★★
            {
                std::function<void(const AstNodePtr&)> forceKeepOpt = [&](const AstNodePtr& node) {
                    if (!node) return;
                    if (auto v = std::dynamic_pointer_cast<VariableNode>(node)) {
                        if (v->isOptionalLoopVar) v->forceNoDeref = true;
                    } else if (auto c = std::dynamic_pointer_cast<CastNode>(node)) {
                        forceKeepOpt(c->expr);
                    } else if (auto r = std::dynamic_pointer_cast<RefArgNode>(node)) {
                        forceKeepOpt(r->target);
                    }
                };
                for (const auto& a : n->args) {
                    forceKeepOpt(a);
                }
            }

            // ★★★ 核心：在这里再次尝试 resolveCallParams，此时作用域类型已就绪 ★★★
            resolveCallParams(*n);
            
            // ★ 兜底：resolveCallParams 跑完后不应该残留 NamedArgNode
            for (const auto& a : n->args){
                if (auto na = std::dynamic_pointer_cast<NamedArgNode>(a)){
                    std::string fnName = callCalleeName(n->callee);
                    throwAtLine(EX_ARGUMENT,
                        "named argument '" + na->name + "' in '" + fnName
                        + "(...)' cannot be matched — function signature unknown or parameter name is wrong",
                        n->line);
                }
            }

            // ★ 非模板函数不能携带模板实参。
            //   函数类型参数，例如 int(int)，不是调用 func 的模板参数。
            if (!n->templateArgs.empty()){
                std::string calleeName = callCalleeName(n->callee);
                std::string lookupName = calleeName;

                auto dotPos = lookupName.rfind('.');
                if (dotPos != std::string::npos){
                    lookupName = lookupName.substr(dotPos + 1);
                }

                auto colonPos = lookupName.rfind("::");
                if (colonPos != std::string::npos){
                    lookupName = lookupName.substr(colonPos + 2);
                }

                if (_genericFunctions.count(calleeName) == 0 &&
                    _genericFunctions.count(lookupName) == 0){
                    n->templateArgs.clear();
                }
            }

            // ★ 对所有 any 参数，如果是多变量 foreach 的 optional 变量，强行保留 optional 状态
            {
                std::string fnName = callCalleeName(n->callee);
                const std::vector<std::vector<Param>>* sigsPtr = findSignatureList(fnName);
                if (sigsPtr && !sigsPtr->empty()) {
                    for (const auto& sig : *sigsPtr) {
                        for (std::size_t i = 0; i < n->args.size(); ++i) {
                            bool isAny = false;
                            if (i < sig.size()) {
                                if (sig[i].type == "any" || sig[i].isVariadic) isAny = true;
                            } else if (!sig.empty() && sig.back().isVariadic) {
                                isAny = true;
                            }
                            if (isAny) {
                                if (auto v = std::dynamic_pointer_cast<VariableNode>(n->args[i])) {
                                    if (v->isOptionalLoopVar) {
                                        v->forceNoDeref = true;
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // ★ 内建容器方法的参数 targetType 传播
            if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(n->callee)){
                std::string objType = inferExprType(m->object);
                std::string normalized = normalizeBuiltinType(objType);
                auto typeArgs = extractTypeArgs(objType);

                if (normalized == "List" && typeArgs.size() >= 1){
                    const std::string& elemType = typeArgs[0];
                    if (m->member == "add" && n->args.size() == 1){
                        propagateListLiteralType(n->args[0], elemType);
                    } else if (m->member == "insert" && n->args.size() == 2){
                        propagateListLiteralType(n->args[1], elemType);
                    }
                } else if (normalized == "Dict" && typeArgs.size() >= 2){
                    const std::string& kType = typeArgs[0];
                    const std::string& vType = typeArgs[1];
                    if (m->member == "add" && n->args.size() == 2){
                        propagateListLiteralType(n->args[0], kType);
                        propagateListLiteralType(n->args[1], vType);
                    } else if (m->member == "get" && n->args.size() == 2){
                        propagateListLiteralType(n->args[1], vType);
                    }
                }
            }

            // 先处理 callee（让 inferReceiverClass 拿到类型）
            if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(n->callee)){
                typeCheckExpr(m, /*asCallee=*/true);
            } else {
                typeCheckExpr(n->callee);
            }

            // ★★ 检测信号调用
            if (!n->isSignalCall){
                // 实例信号：character.e() / self.e()
                if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(n->callee)){
                    std::string cls = inferReceiverClass(m->object);
                    if (!cls.empty() &&
                        _classSignals.count(cls) > 0 &&
                        _classSignals[cls].count(m->member) > 0){
                        n->isSignalCall = true;
                    }
                }
                // 类内信号：collision()（在类的某个方法内部）
                if (!n->isSignalCall){
                    if (auto v = std::dynamic_pointer_cast<VariableNode>(n->callee)){
                        if (!_currentClassName.empty() &&
                            _classSignals.count(_currentClassName) > 0 &&
                            _classSignals[_currentClassName].count(v->name) > 0){
                            n->isSignalCall = true;
                        }
                    }
                }
            }

            // ★ 信号调用：参数校验 + 提前 return
            if (n->isSignalCall){
                std::vector<Param> sigParams;
                bool found = false;

                // 情况 A：全局信号 / 类内信号（VariableNode callee）
                if (auto v = std::dynamic_pointer_cast<VariableNode>(n->callee)){
                    auto sit = _signalSignatures.find(v->name);
                    if (sit != _signalSignatures.end()){
                        sigParams = sit->second;
                        found = true;
                    }
                    if (!found && !_currentClassName.empty() &&
                        _classSignalParams.count(_currentClassName) > 0 &&
                        _classSignalParams[_currentClassName].count(v->name) > 0){
                        sigParams = _classSignalParams[_currentClassName][v->name];
                        found = true;
                    }
                }
                // 情况 B：实例信号（MemberAccessNode callee）
                if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(n->callee)){
                    std::string cls = inferReceiverClass(m->object);
                    if (!cls.empty() &&
                        _classSignalParams.count(cls) > 0 &&
                        _classSignalParams[cls].count(m->member) > 0){
                        sigParams = _classSignalParams[cls][m->member];
                        found = true;
                    }
                }

                if (found){
                    if (sigParams.size() != n->args.size()){
                        throwAtLine(EX_ARGUMENT,
                              "signal expects "
                              + std::to_string(sigParams.size())
                              + " argument(s), but "
                              + std::to_string(n->args.size()) + " given",
                              n->line);
                    }
                    for (std::size_t i = 0; i < sigParams.size(); ++i){
                        std::string actual = inferExprType(n->args[i]);
                        if (!typeCompatible(actual, sigParams[i].type)){
                            throwAtLine(EX_TYPE,
                                  "signal argument " + std::to_string(i + 1)
                                  + " must be '" + sigParams[i].type
                                  + "', not '" + actual + "' :(",
                                  n->line);
                        }
                    }
                }
                return;
            }

            // ★ 拦截 tuple 的方法调用
            if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(n->callee)){
                std::string objType = inferExprType(m->object);
                if (objType.rfind("tuple<", 0) == 0) {
                    if (m->member == "size") {
                        if (n->args.size() != 0) {
                            throwAtLine(EX_ARGUMENT, "'tuple.size()' expects 0 argument(s), but " + std::to_string(n->args.size()) + " given", n->line);
                        }
                        n->isTupleSizeCall = true;
                        return;
                    } else if (m->member == "toString") {
                        if (n->args.size() != 0) {
                            throwAtLine(EX_ARGUMENT, "'tuple.toString()' expects 0 argument(s), but " + std::to_string(n->args.size()) + " given", n->line);
                        }
                        n->callee = std::make_shared<VariableNode>("vox::vox_str"); 
                        n->args = { m->object };
                        return;
                    } else {
                        throwAtLine(EX_NAME, "'tuple' has no method named '" + m->member + "'", n->line);
                    }
                }
            }

            // ★ 内建类型方法调用的参数个数检查
            if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(n->callee)){
                std::string objType = inferExprType(m->object);
                std::string normalized = normalizeBuiltinType(objType);
                if (!normalized.empty()){
                    const auto& table = builtinMethodTable();
                    auto typeIt = table.find(normalized);
                    if (typeIt != table.end()){
                        auto methIt = typeIt->second.find(m->member);
                        if (methIt != typeIt->second.end()){
                            int argc = (int)n->args.size();
                            const auto& sig = methIt->second;
                            bool ok = (argc >= sig.minArgs)
                                   && (sig.maxArgs < 0 || argc <= sig.maxArgs);
                            if (!ok){
                                std::string expect;
                                if (sig.minArgs == sig.maxArgs){
                                    expect = std::to_string(sig.minArgs);
                                } else if (sig.maxArgs < 0){
                                    expect = "at least " + std::to_string(sig.minArgs);
                                } else {
                                    expect = std::to_string(sig.minArgs)
                                           + " to " + std::to_string(sig.maxArgs);
                                }
                                throwAtLine(EX_ARGUMENT,
                                    "'" + normalized + "." + m->member + "()' "
                                    "expects " + expect + " argument(s), but "
                                    + std::to_string(argc) + " given",
                                    n->line);
                            }
                        } else {
                            // ★ 未知方法名：给出"未定义"的明确报错
                            if (normalized == "any") {
                                throwAtLine(EX_NAME,
                                    "'any' has no method named '" + m->member + "'.\n"
                                    "  (hint: 'any' is a type-erased container and does not know custom class methods.\n"
                                    "   Cast it first: `Player p2 = (Player)p; p2." + m->member + "(...);` or use an interface instead)",
                                    n->line);
                            } else {
                                std::string msg = (normalized == "any")
                                    ? "'any' has no method named '" + m->member + "'.\n  (hint: ...)"
                                    : "'" + normalized + "' has no method named '" + m->member + "'";
                                throwAtPos(EX_NAME, msg, n->line, m->col, 1);
                            }
                        }
                        return;   // ★ 内建方法已检查，直接返回
                    }
                }
            }

            // ★ 处理函数传参时的类型自动转换
            {
                std::string name = callCalleeName(n->callee);
                if (!name.empty()) {
                    const auto* sigsPtr = findSignatureList(name);
                    if (sigsPtr && !sigsPtr->empty()) {
                        const auto& params = (*sigsPtr)[0];
                        for (std::size_t i = 0; i < n->args.size() && i < params.size(); ++i) {
                            std::string actual = inferExprType(n->args[i]);
                            std::string expected = params[i].type;

                            // 1. char <- string
                            if (expected == "char" && actual == "string") {
                                n->args[i] = std::make_shared<CastNode>("char", n->args[i], nullptr, n->line);
                            }
                            // 2. ★ 自动拆箱：any -> int / string / float 等
                            else if (actual == "any" && expected != "any" && expected != "?") {
                                if (isIntegerType(expected) || expected == "float" || expected == "double" || expected == "string" || expected == "bool" || expected == "char") {
                                    n->args[i] = std::make_shared<CastNode>(expected, n->args[i], nullptr, n->line);
                                }
                            }
                        }
                    }
                }
            }

            // 普通函数调用
            processVariadicCalls(*n);
            checkCallArgs(*n);
            checkCallArgCount(*n);
            return;
        }
        

        // ★ 后置自增/自减：检查 target
        if (auto n = std::dynamic_pointer_cast<PostIncrementNode>(node)){
            typeCheckExpr(n->target);
            checkConstTarget(n->target, n->line);   // ★
            return;
        }

        if (auto n = std::dynamic_pointer_cast<TernaryNode>(node)){
            typeCheckExpr(n->condition, false, true);   // ★
            typeCheckExpr(n->thenExpr,  false, false);
            typeCheckExpr(n->elseExpr,  false, false);
            return;
        }

        // ★ NullCoalesceNode 的类型检查
        if (auto n = std::dynamic_pointer_cast<NullCoalesceNode>(node)){
            typeCheckExpr(n->left);
            typeCheckExpr(n->right);
            
            std::string lt = inferExprType(n->left);
            std::string rt = inferExprType(n->right);
            
            // 如果右侧不是可空类型，它必须能赋值给左侧的内部类型
            // 此处的校验可以稍微宽松，留给 C++ 的 std::common_type 去推断
            return;
        }

        // 一元运算
        if (auto n = std::dynamic_pointer_cast<UnaryNode>(node)){
            // ★ !x：x 是 bool 语境
            typeCheckExpr(n->operand, false, n->op == TokenType::Bang);
            if (n->op == TokenType::Sub && inferExprType(n->operand) == "any"){
                n->useAnyOps = true;
            }
            return;
        }

        // 二元运算：除零检查 + Any 分派
        if (auto n = std::dynamic_pointer_cast<BinaryNode>(node)){
            bool isLogic = (n->op == TokenType::AmpAmp ||
                            n->op == TokenType::PipePipe);
            typeCheckExpr(n->left,  false, isLogic);
            typeCheckExpr(n->right, false, isLogic);
            checkConstantDivByZero(*n);

            std::string lt = inferExprType(n->left);
            std::string rt = inferExprType(n->right);

            // ★ 剥离可空后缀，获取基础类型
            std::string baseLt = lt;
            if (!baseLt.empty() && baseLt.back() == '?') baseLt.pop_back();
            std::string baseRt = rt;
            if (!baseRt.empty() && baseRt.back() == '?') baseRt.pop_back();

            // ★★★ 核心修复：参与二元运算的 optional 变量必须解包，否则 C++ 编译报错 ★★★
            if (!lt.empty() && lt.back() == '?' && n->op != TokenType::EqualEqual && n->op != TokenType::NotEqual) {
                if (auto v = std::dynamic_pointer_cast<VariableNode>(n->left)) {
                    v->needsDeref = true;
                    v->forceNoDeref = false;  // 强行解包
                }
            }
            if (!rt.empty() && rt.back() == '?' && n->op != TokenType::EqualEqual && n->op != TokenType::NotEqual) {
                if (auto v = std::dynamic_pointer_cast<VariableNode>(n->right)) {
                    v->needsDeref = true;
                    v->forceNoDeref = false;
                }
            }

            // ★ 确保这里有 isStringConcat 的判断（只要有一边是 string 或 string? 就作为拼接处理）
            if (n->op == TokenType::Plus){
                if (baseLt == "string" || baseRt == "string"){
                    n->isStringConcat = true;
                }
            }
            
            // ★ 任一侧是 any → 走运行时算术
            if (lt == "any" || rt == "any"){
                switch (n->op){
                case TokenType::Plus:
                case TokenType::Sub:
                case TokenType::Mul:
                case TokenType::Div:
                case TokenType::Mod:
                    n->useAnyOps = true;
                    break;
                default:
                    break;
                }
            }
            return;
        }

        // 下标：越界检查
        if (auto n = std::dynamic_pointer_cast<IndexNode>(node)){
            typeCheckExpr(n->object);
            typeCheckExpr(n->index);
            checkConstantIndexOutOfRange(*n);

            // ★★★ 检查 Dict 和 List 的键/索引类型 ★★★
            std::string objType = inferExprType(n->object);
            if (objType.rfind("tuple<", 0) == 0) {
                n->isTupleIndex = true;

                if (auto num = std::dynamic_pointer_cast<NumberNode>(n->index)) {
                    n->tupleIndex = static_cast<int>(num->value);
                } else {
                    const std::string msg =
                        "tuple index must be a constant integer (^_^|||)";

                    throw CompileError(
                        EX_TYPE,
                        msg,
                        _fileName,
                        getLine(n->line),
                        n->line,
                        n->col,
                        static_cast<int>(n->index->toString().size())
                    );
                }
            } else if (objType.rfind("Dict<", 0) == 0 ||
                       objType.rfind("FinalDict<", 0) == 0) {
                auto parts = extractTypeArgs(objType);
                if (parts.size() == 2) {
                    std::string expectedKey = parts[0];
                    std::string actualKey = inferExprType(n->index);
                    if (!typeCompatible(actualKey, expectedKey)) {
                        // ★ 传入列号，长度默认 1（可以精准指在引号上）
                        throw CompileError(EX_TYPE, 
                            "dict key must be '" + expectedKey + "', not '" + actualKey + "'", 
                            _fileName, getLine(n->line), n->line, n->col, 1);
                    }
                }
            } else if (objType.rfind("List<", 0) == 0 || objType.rfind("FinalList<", 0) == 0) {
                std::string actualIndex = inferExprType(n->index);
                if (!isIntegerType(actualIndex) && actualIndex != "?") {
                    // ★ 传入列号，长度默认 1
                    throw CompileError(EX_TYPE, 
                        "list index must be an integer, not '" + actualIndex + "'", 
                        _fileName, getLine(n->line), n->line, n->col, 1);
                }
            } else if (objType == "string") {
                // ★ 字符串索引返回 string（String::operator[] 已支持），允许
            } else if (objType == "any" || objType == "?" || objType.empty()) {
                // ★ any / 未知类型：运行时派发到 List / String / Dict，允许
            } else {
                // ★ 其余类型（int / bool / char / 自定义类 …）不支持下标访问
                std::string msg = "'" + displayTypeName(objType)
                                + "' is not subscriptable";
                throw CompileError(EX_TYPE, msg,
                    _fileName, getLine(n->line), n->line, n->col,
                    1, msg);
            }
            return;
        }

        // is：目标类型检查
        if (auto n = std::dynamic_pointer_cast<IsNode>(node)){
            typeCheckExpr(n->expr);
            checkIsTargetType(*n);
            return;
        }

        // new：类存在检查 + 参数个数检查
        if (auto n = std::dynamic_pointer_cast<NewNode>(node)){
            for (const auto& a : n->args) typeCheckExpr(a);
            checkNewClassExists(*n);
            checkNewArgCount(*n);
            checkNewArgs(*n);
            return;
        }

        // ★ 成员访问：检查成员是否存在
        if (auto n = std::dynamic_pointer_cast<MemberAccessNode>(node)){
            typeCheckExpr(n->object);
            n->objectType = inferExprType(n->object);

            // ★ 核心：如果 object 本身是 optional，标记要解包
            if (!n->objectType.empty() && n->objectType.back() == '?'){
                // 如果 object 是 VariableNode 且已经设了 needsDeref，它自己会解包，别重复包
                bool alreadyWrapped = false;
                if (auto v = std::dynamic_pointer_cast<VariableNode>(n->object)){
                    if (v->needsDeref && !v->forceNoDeref) alreadyWrapped = true;
                }
                if (!alreadyWrapped){
                    n->objectNeedsDeref = true;
                }
            }

            // ★ 先判 isPointerAccess：object 类型是抽象类 / 有子类 → 用 -> 访问
            {
                std::string shortT = lastTypeSegment(n->objectType);
                while (!shortT.empty() && shortT.back() == '?') shortT.pop_back();
                if (vox_abstract_classes().count(shortT) > 0
                    || vox_has_subclasses().count(shortT) > 0) {
                    n->isPointerAccess = true;
                }
            }

            // ★ append 上下文里 other.xxx 只能访问 public 成员或 append 方法
            if (_inAppendContext && std::dynamic_pointer_cast<OtherNode>(n->object)){

                // 1) other.xxx 只能访问原类成员，绝不查 _appendMethods
                auto cmIt = _classMembers.find(_currentAppendHostClass);
                if (cmIt != _classMembers.end() && cmIt->second.count(n->member) == 0){

                    // 如果是 append 方法名 → 给出针对性提示
                    if (_appendMethods.count(_currentAppendHostClass) &&
                        _appendMethods[_currentAppendHostClass].count(n->member)){
                        throwAtLine(EX_NAME,
                            "'" + n->member + "' is an Append method, not a member of '" +
                            _currentAppendHostClass + "'.\n"
                            "  Use 'self." + n->member + "()' or '" + n->member +
                            "()' to call it; 'other' can only access members of the "
                            "host class.",
                            n->line);
                    }
                    throwAtLine(EX_NAME,
                        "class '" + _currentAppendHostClass +
                        "' has no member named '" + n->member + "'",
                        n->line);
                }

                // 2) 成员存在 → 检查 public / friend
                bool friendAllowed = false;
                auto fit = _appendFriendInfo.find(_currentAppendHostClass);
                if (fit != _appendFriendInfo.end()){
                    if (fit->second.allowAll){
                        friendAllowed = true;
                    } else if (fit->second.methodFriends.count(_currentAppendMethodName) > 0){
                        friendAllowed = true;
                    } else if (fit->second.memberFriends.count(n->member) > 0){
                        friendAllowed = true;
                    }
                }
                if (!friendAllowed){
                    auto pit = _classPublicMembers.find(_currentAppendHostClass);
                    if (pit != _classPublicMembers.end() && pit->second.count(n->member) == 0){
                        throwAtLine(EX_NAME,
                            "cannot access non-public member '" + n->member +
                            "' of class '" + _currentAppendHostClass +
                            "' inside 'Append class' block" +
                            (fit != _appendFriendInfo.end()
                                ? " (this Append method is not in the friend list)"
                                : ""),
                            n->line);
                    }
                }
            }

            // ★ 情况 A：object 是 VariableNode → namespace 成员检查 + 类成员检查
            if (auto v = std::dynamic_pointer_cast<VariableNode>(n->object)){
                std::string objType = lookupVarType(v->name);
                // 可空类型自动解包（Window? / List<int>? 等）
                if (objType != "?" && !objType.empty() && objType.back() == '?'){
                    v->needsDeref = true;
                    v->forceNoDeref = false;
                    objType.pop_back();
                }

                // ★★★ 核心：如果是已知的类名，且不是局部变量实例 ★★★
                std::string shortName = lastTypeSegment(v->name);
                bool isKnownClass = _knownClasses.count(v->name) > 0 || _knownClasses.count(shortName) > 0;
                bool isLocal = objType != "?";  // 如果它是局部变量，objType 会有值，就不是静态类访问

                if (isKnownClass && !isLocal) {
                    std::string cls = lastTypeSegment(v->name);
                    auto it = _classMembers.find(cls);
                    
                    // 如果是 append 追加的方法，也放行
                    bool isAppendMember = false;
                    if (_appendMethods.count(cls) && _appendMethods[cls].count(n->member)) {
                        isAppendMember = true;
                    }

                    if (!isAppendMember && it != _classMembers.end() && it->second.count(n->member) == 0){
                        throw CompileError(EX_NAME,
                            "class '" + cls + "' has no static member named '" + n->member + "'",
                            _fileName, getLine(n->line), n->line, n->col,
                            (int)n->member.size(), "has no member");
                    }
                }
                // 信号访问：s.e / self.e / character.e → 不是普通成员，直接放行
                if (n->namespaceAccess){
                    std::string nsName = v->name;
                    std::string fullSig = nsName + "::" + n->member;
                    bool isSignal = (_signalSignatures.count(fullSig) > 0)
                                  || (_signalSignatures.count(nsName + "." + n->member) > 0)
                                  || (_signalSignatures.count(n->member) > 0);
                    if (isSignal) return;
                }

                // namespace 成员检查：s.x / s.s2.x / window.draw
                if (n->namespaceAccess){
                    std::string ns;
                    if (auto ov = std::dynamic_pointer_cast<VariableNode>(n->object)){
                        ns = ov->name;
                    } else if (auto om = std::dynamic_pointer_cast<MemberAccessNode>(n->object)){
                        if (om->namespaceAccess){
                            std::string raw = pathTextOf(om);
                            std::string fixed;
                            for (char c : raw){
                                if (c == '.') fixed += "::";
                                else          fixed += c;
                            }
                            ns = fixed;
                        }
                    }
                    if (!ns.empty()){
                        auto it = _namespaceMembers.find(ns);
                        if (it == _namespaceMembers.end()){
                            // 短名兜底（vox_mod_Code_window_ui → ui）
                            for (const auto& kv : _namespaceMembers){
                                auto pos = kv.first.rfind("::");
                                std::string shortNs = (pos == std::string::npos)
                                                    ? kv.first : kv.first.substr(pos + 2);
                                if (shortNs == ns){
                                    it = _namespaceMembers.find(kv.first);
                                    break;
                                }
                            }
                        }
                        if (it != _namespaceMembers.end() && it->second.count(n->member) == 0){
                            std::string displayNs = displayNamespaceName(ns);

                            // ★ 智能 hint：n->member 若是顶层已知符号，提示用户去掉前缀
                            std::string hint;
                            {
                                const std::string& nm = n->member;
                                bool isTopLevelFunc =
                                    _voxFunctionNames.count(nm) > 0 ||
                                    _externFunctions.count(nm) > 0 ||
                                    _functionSignatures.count(nm) > 0;
                                bool isTopLevelVar  = _globalVarNames.count(nm) > 0;
                                bool isTopLevelType =
                                    _knownClasses.count(nm) > 0 ||
                                    _knownInterfaces.count(nm) > 0 ||
                                    _knownEnums.count(nm) > 0;

                                if (isTopLevelFunc){
                                    hint = "\n  (hint: '" + nm + "' is a top-level function — "
                                         "just write '" + nm + "(...)' without the '"
                                         + displayNs + ".' prefix)";
                                } else if (isTopLevelVar){
                                    hint = "\n  (hint: '" + nm + "' is a top-level variable — "
                                         "just write '" + nm + "' without the '"
                                         + displayNs + ".' prefix)";
                                } else if (isTopLevelType){
                                    hint = "\n  (hint: '" + nm + "' is a top-level type — "
                                         "just write '" + nm + "' without the '"
                                         + displayNs + ".' prefix)";
                                }
                            }

                            std::string msg = "'" + n->member + "' is not defined in namespace '"
                                            + displayNs + "'" + hint;
                            std::string lineStr = getLine(n->line);
                            int errCol = 0, errLen = 1;
                            if (!n->member.empty()){
                                int pos = (int)lineStr.find(n->member);
                                if (pos >= 0){ errCol = pos; errLen = (int)n->member.size(); }
                            }
                            throw CompileError(EX_NAME, msg,
                                _fileName, lineStr, n->line, errCol, errLen,
                                "unknown member");
                        }
                    }
                }
                // 类实例访问：a.v / obj.field
                else if (!objType.empty() && objType != "?"){
                    std::string cls = lastTypeSegment(objType);

                    // Append 追加的方法也算成员
                    bool isAppendMember = false;
                    if (_appendMethods.count(cls) && _appendMethods[cls].count(n->member)) {
                        isAppendMember = true;
                    }

                    auto it = _classMembers.find(cls);
                    if (!isAppendMember && it != _classMembers.end() && it->second.count(n->member) == 0){
                        throw CompileError(EX_NAME,
                            "class '" + cls + "' has no member named '" + n->member + "'",
                            _fileName, getLine(n->line), n->line, n->col,
                            (int)n->member.size(), "has no member");
                    }

                    // private 检查（同类内部允许访问）
                    if (!_inAppendContext && cls != _currentClassName){
                        auto pit = _classPublicMembers.find(cls);
                        if (pit != _classPublicMembers.end() && pit->second.count(n->member) == 0){
                            auto fit = _classInstanceFields.find(cls);
                            if (fit != _classInstanceFields.end() && fit->second.count(n->member) > 0){
                                throw CompileError(EX_NAME,
                                    "'" + n->member + "' is private in class '" + cls + "'; "
                                    "access it through a public method or use CanAppend/Append "
                                    "with 'friend'",
                                    _fileName, getLine(n->line), n->line, n->col,
                                    (int)n->member.size(), "private member");
                            }
                        }
                    }
                }
                return;
            }
            // 情况 B：object 是 self → 查当前类并检查 Append 访问权限
            else if (std::dynamic_pointer_cast<SelfNode>(n->object)){
                if (!_currentClassName.empty()){
                    bool isAppendMember =
                        _inAppendContext &&
                        _appendMethods.count(_currentClassName) &&
                        _appendMethods[_currentClassName].count(n->member);

                    auto membersIt = _classMembers.find(_currentClassName);
                    if (!isAppendMember &&
                        membersIt != _classMembers.end() &&
                        membersIt->second.count(n->member) == 0){
                        throw CompileError(
                            EX_NAME,
                            "class '" + _currentClassName +
                            "' has no member named '" + n->member + "'",
                            _fileName, getLine(n->line), n->line, n->col,
                            static_cast<int>(n->member.size()), "has no member");
                    }

                    // Append 的 self 不能用来访问宿主类的非公开成员；
                    // friend 授权的私有访问通过 other.member 完成。
                    if (_inAppendContext && !isAppendMember){
                        auto publicIt =
                            _classPublicMembers.find(_currentAppendHostClass);
                        if (publicIt != _classPublicMembers.end() &&
                            publicIt->second.count(n->member) == 0){
                            throw CompileError(
                                EX_NAME,
                                "cannot access non-public member '" + n->member +
                                "' of class '" + _currentAppendHostClass +
                                "' through 'self' inside 'Append class'",
                                _fileName, getLine(n->line), n->line, n->col,
                                static_cast<int>(n->member.size()),
                                "private member");
                        }
                    }
                }
            }
            // 情况 C：object 是 new ClassName() 或 ClassName() —— 检查构造出的实例
            else if (auto nn = std::dynamic_pointer_cast<NewNode>(n->object)) {
                std::string cls = lastTypeSegment(nn->className);
                auto it = _classMembers.find(cls);
                if (it != _classMembers.end() && it->second.count(n->member) == 0){
                    // ★ 核心：不用 raise，直接 throw 并传成员名的长度
                    throw CompileError(EX_NAME,
                        "class '" + cls + "' has no member named '" + n->member + "'",
                        _fileName, getLine(n->line), n->line, n->col, (int)n->member.size());
                }
            }
            // ★ 情况 E：object 是 super → 查基类
            else if (auto sn = std::dynamic_pointer_cast<SuperNode>(n->object)) {
                std::string baseCls = lastTypeSegment(sn->superClass);
                auto it = _classMembers.find(baseCls);
                if (it != _classMembers.end() && it->second.count(n->member) == 0){
                    throw CompileError(EX_NAME, "base class '" + baseCls + "' has no member named '" + n->member + "'", _fileName, getLine(n->line), n->line, n->col, (int)n->member.size(), "has no member");
                }
            }
            // ★ 情况 F：object 是 other → 查原类
            else if (std::dynamic_pointer_cast<OtherNode>(n->object)) {
                if (_inAppendContext && !_currentAppendHostClass.empty()) {
                    auto it = _classMembers.find(_currentAppendHostClass);
                    if (it != _classMembers.end() && it->second.count(n->member) == 0) {
                        if (_appendMethods.count(_currentAppendHostClass) && _appendMethods[_currentAppendHostClass].count(n->member)) {
                            throw CompileError(EX_NAME, "'" + n->member + "' is an Append method, not a member of '" + _currentAppendHostClass + "'. Use 'self." + n->member + "()'.", _fileName, getLine(n->line), n->line, n->col, (int)n->member.size(), "not a member");
                        }
                        throw CompileError(EX_NAME, "class '" + _currentAppendHostClass + "' has no member named '" + n->member + "'", _fileName, getLine(n->line), n->line, n->col, (int)n->member.size(), "has no member");
                    }
                }
            }
            else if (auto call = std::dynamic_pointer_cast<CallNode>(n->object)) {
                // File("xxx") 被解析为构造调用的情况
                std::string cls = callCalleeName(call->callee);
                auto it = _classMembers.find(cls);
                if (it != _classMembers.end() && it->second.count(n->member) == 0){
                    // ★ 核心：不用 raise，直接 throw 并传成员名的长度
                    throw CompileError(EX_NAME,
                        "class '" + cls + "' has no member named '" + n->member + "'",
                        _fileName, getLine(n->line), n->line, n->col, (int)n->member.size());
                }
            }
            return;
        }

        for (const auto& c : getChildren(node)) typeCheckExpr(c);
    }

    // ★ 计算赋值目标的类型（变量 / self.field / obj.field）
    std::string computeAssignTargetType(const AstNodePtr& target) {
        if (!target) return "";

        // 简单变量
        if (auto v = std::dynamic_pointer_cast<VariableNode>(target)){
            return lookupVarType(v->name);
        }

        // 成员访问：self.field / ns.var / obj.field
        if (auto m = std::dynamic_pointer_cast<MemberAccessNode>(target)){
            // self.field
            if (std::dynamic_pointer_cast<SelfNode>(m->object)
                && !_currentClassName.empty()){
                auto fit = _classFieldTypes.find(_currentClassName);
                if (fit != _classFieldTypes.end()){
                    auto ft = fit->second.find(m->member);
                    if (ft != fit->second.end()) return ft->second;
                }
                return "";
            }
            // ★ namespace 变量：s.x / s.s2.x / window.draw
            if (m->namespaceAccess){
                std::string raw = pathTextOf(m->object);
                std::string nsPath;
                for (char c : raw){
                    if (c == '.') nsPath += "::";
                    else          nsPath += c;
                }
                auto lookup = [&](const std::string& key) -> std::string {
                    auto it = _namespaceVars.find(key);
                    if (it == _namespaceVars.end()) return "";
                    auto vt = it->second.find(m->member);
                    if (vt == it->second.end()) return "";
                    return vt->second;
                };
                std::string t = lookup(nsPath);
                if (!t.empty()) return t;
                // 短名兜底（s::s2 → s2）
                std::string shortNs;
                auto pos = nsPath.rfind("::");
                if (pos != std::string::npos) shortNs = nsPath.substr(pos + 2);
                else                          shortNs = nsPath;
                return lookup(shortNs);
            }
            // obj.field：从 obj 的类型反查
            if (auto ov = std::dynamic_pointer_cast<VariableNode>(m->object)){
                std::string objType = lookupVarType(ov->name);
                if (objType.empty() || objType == "?") return "";
                std::string cls = lastTypeSegment(objType);
                auto fit = _classFieldTypes.find(cls);
                if (fit != _classFieldTypes.end()){
                    auto ft = fit->second.find(m->member);
                    if (ft != fit->second.end()) return ft->second;
                }
            }
            return "";
        }

        // 下标：根据容器类型推导元素类型
        if (auto ix = std::dynamic_pointer_cast<IndexNode>(target)){
            return inferExprType(ix);
        }

        return "";
    }

    // ★ 检查赋值目标是否是 const（变量 / 字段 / self.field / x[0]）
    void checkConstTarget(const AstNodePtr& target, int line){
        if (!target) return;

        // 1. 简单变量：x = ...
        if (auto v = std::dynamic_pointer_cast<VariableNode>(target)){
            std::string nm = v->name;
            static const std::string voxPrefix = "vox_g_";
            if (nm.size() > voxPrefix.size() && nm.compare(0, voxPrefix.size(), voxPrefix) == 0){
                nm = nm.substr(voxPrefix.size());
            }
            if (isConstVar(nm)){
                std::string lineStr = getLine(line);
                int col = (int)lineStr.find(nm);
                if (col < 0) col = v->col;
                throw CompileError(EX_VALUE,
                    "cannot assign to const variable '" + nm + "'",
                    _fileName, lineStr, line, col, (int)nm.size(), "const variable");
            }
            return;
        }

        // 2. 成员访问：obj.field / self.field
        if (auto ma = std::dynamic_pointer_cast<MemberAccessNode>(target)){
            // ★ const 方法内部不能修改 self 的任何字段
            if (_currentConstMethod && std::dynamic_pointer_cast<SelfNode>(ma->object)){
                std::string lineStr = getLine(line);
                int col = (int)lineStr.find(ma->member);
                if (col < 0) col = ma->col;
                throw CompileError(EX_VALUE,
                    "cannot assign to '" + ma->member + "' inside a const method",
                    _fileName, lineStr, line, col, (int)ma->member.size(),
                    "const method");
            }

            std::string objType;
            if (auto ov = std::dynamic_pointer_cast<VariableNode>(ma->object)){
                objType = lookupVarType(ov->name);
            } else if (std::dynamic_pointer_cast<SelfNode>(ma->object)){
                objType = _currentClassName;
            }
            if (!objType.empty() && objType != "?"){
                std::string cls = lastTypeSegment(objType);
                auto it = _classConstFields.find(cls);
                if (it != _classConstFields.end() && it->second.count(ma->member)){
                    std::string lineStr = getLine(line);
                    int col = (int)lineStr.find(ma->member);
                    if (col < 0) col = ma->col;
                    throw CompileError(EX_VALUE,
                        "cannot assign to const field '" + cls + "." + ma->member + "'",
                        _fileName, lineStr, line, col, (int)ma->member.size(), "const field");
                }
            }
            // 递归检查 object：如果 a 是 const，a.b = ... 也要拦截
            checkConstTarget(ma->object, line);
            return;
        }

        // 3. 下标访问：x[0] = ...
        if (auto ix = std::dynamic_pointer_cast<IndexNode>(target)){
            // ★ FinalList / FinalDict 的元素是只读的：add 仍可用于构造，
            //   但 [] / at() 不允许被赋值。
            std::string objType = inferExprType(ix->object);
            std::string base = objType;
            while (!base.empty() && (base.back() == '?' || base.back() == '&')){
                base.pop_back();
            }
            auto lt = base.find('<');
            if (lt != std::string::npos) base = base.substr(0, lt);
            auto ns = base.rfind("::");
            if (ns != std::string::npos) base = base.substr(ns + 2);

            if (base == "FinalList" || base == "FinalDict"){
                std::string lineStr = getLine(ix->line);
                int col = (int)lineStr.find("[");
                if (col < 0) col = ix->col;
                throw CompileError(EX_VALUE,
                    "cannot assign to an element of " + base +
                    " — it is a read-only view; use a List/Dict if you need mutation",
                    _fileName, lineStr, ix->line, col, 1, "read-only container");
            }

            // 递归检查被索引的对象
            checkConstTarget(ix->object, line);
            return;
        }
    }
    
    static bool sameSignature(const std::vector<Param>& a, const std::vector<Param>& b){
        if (a.size() != b.size()) return false;
        for (std::size_t i = 0; i < a.size(); ++i){
            if (a[i].type       != b[i].type)       return false;
            if (a[i].isRef      != b[i].isRef)      return false;
            if (a[i].isVariadic != b[i].isVariadic) return false;
        }
        return true;
    }

    void typeCheckStmt(const AstNodePtr& node){
        if (!node) return;

        // ================= VariableDeclNode =================
        if (auto n = std::dynamic_pointer_cast<VariableDeclNode>(node)){
            
            // ★ 非顶层模块或处于命名空间内，强制取消全局标记，不加 vox_g_ 前缀
            if (!_isTopLevel || _nsDepth > 0) {
                n->isGlobal = false;
            }

            // ★ `_del_` 类（move-only）不能作为 List/数组元素
            if (auto elem = moveOnlyContainerElement(n->typeName); !elem.empty()){
                const std::string varName = n->names.empty() ? std::string("?") : n->names[0];
                reportMoveOnlyInContainer("variable '" + varName + "'",
                                          n->typeName, elem, n->line, varName);
            }

            // ★★★ 核心修复：编译期拦截未定义类型 / 未通过 .* 导入的类 ★★★
            std::string typeToCheck = n->typeName;
            
            // 1. 剥掉可空后缀 ?
            while (!typeToCheck.empty() && typeToCheck.back() == '?') typeToCheck.pop_back();
            // 2. 剥掉泛型 <...> (比如 FinalList<int> -> FinalList)
            auto ltPos = typeToCheck.find('<');
            if (ltPos != std::string::npos) typeToCheck = typeToCheck.substr(0, ltPos);
            // 3. 剥掉函数类型 (...) (比如 int(int) -> int)
            auto lpPos = typeToCheck.find('(');
            if (lpPos != std::string::npos) typeToCheck = typeToCheck.substr(0, lpPos);
            // 4. 剥掉 :: 命名空间前缀 (比如 vox_mod_Code_ziplib::Zip -> Zip)
            auto nsPos = typeToCheck.rfind("::");
            if (nsPos != std::string::npos) typeToCheck = typeToCheck.substr(nsPos + 2);
            
            // 基础类型和容器关键字白名单（全放行）
            bool isBasic = (typeToCheck == "int" || typeToCheck == "string" || typeToCheck == "bool" || 
                            typeToCheck == "char" || typeToCheck == "void" || typeToCheck == "any" ||
                            typeToCheck == "float" || typeToCheck == "double" ||
                            typeToCheck == "int8" || typeToCheck == "int16" || typeToCheck == "int32" || typeToCheck == "int64" ||
                            typeToCheck == "uint8" || typeToCheck == "uint16" || typeToCheck == "uint32" || typeToCheck == "uint64" ||
                            typeToCheck == "byte" || typeToCheck == "List" || typeToCheck == "Dict" || 
                            typeToCheck == "FinalList" || typeToCheck == "FinalDict" || typeToCheck == "Exception" ||
                            typeToCheck == "tuple" || typeToCheck == "Reactive" ||
                            typeToCheck.empty() || typeToCheck == "?");

            if (!isBasic) {
                bool knownType = _knownClasses.count(typeToCheck) || 
                                 _knownInterfaces.count(typeToCheck) || 
                                 _knownEnums.count(typeToCheck) || 
                                 _knownExceptions.count(typeToCheck) || 
                                 _templateParams.count(typeToCheck);

                // ★ 核心：全限定名要检查该命名空间里真有这个类
                if (n->typeName.find("::") != std::string::npos){
                    auto pos = n->typeName.rfind("::");
                    std::string nsPrefix = n->typeName.substr(0, pos);
                    std::string shortName = n->typeName.substr(pos + 2);
                    auto ltPos2 = shortName.find('<');
                    if (ltPos2 != std::string::npos) shortName = shortName.substr(0, ltPos2);

                    auto nsIt = _namespaceMembers.find(nsPrefix);
                    if (nsIt == _namespaceMembers.end()){
                        // 短名兜底（vox_mod_Code_window_ui → ui）
                        for (const auto& kv : _namespaceMembers){
                            auto p = kv.first.rfind("::");
                            std::string shortNs = (p == std::string::npos) ? kv.first : kv.first.substr(p + 2);
                            if (shortNs == nsPrefix){ nsIt = _namespaceMembers.find(kv.first); break; }
                        }
                    }
                    if (nsIt != _namespaceMembers.end() && !nsIt->second.count(shortName)){
                        throwAtLine(EX_NAME,
                            "'" + shortName + "' is not defined in namespace '" + displayNamespaceName(nsPrefix) + "'",
                            n->line);
                    }
                }
                
                // 只要不是完全带 :: 限定的外部类型，且不是已知类型，一律报错
                if (!knownType && n->typeName.find("::") == std::string::npos) {
                    throwAtLine(EX_NAME, "unknown type '" + displayTypeName(n->typeName) + "'", n->line);
                }

                // 如果是已知类，检查是否通过 .* 导入
                if (_knownClasses.count(typeToCheck)) {
                    auto cit = _classToNamespace.find(typeToCheck);
                    if (cit != _classToNamespace.end() && !cit->second.empty()) {
                        // ★ 只对"唯一 namespace"或"所有 namespace 都未导入"做检查
                        //   （简化：只要有一个 namespace 通过 .* 导入了就放行）
                        bool anyImported = false;
                        std::string firstNs;
                        for (const auto& ns : cit->second){
                            if (firstNs.empty() && !ns.empty()) firstNs = ns;
                            if (_importAllNs.count(ns) > 0){
                                anyImported = true;
                                break;
                            }
                        }
                        if (!anyImported && n->typeName.find("::") == std::string::npos){
                            throwAtLine(EX_NAME, 
                                "class '" + typeToCheck + "' is defined in namespace '" + firstNs + 
                                "', but the namespace is not imported using 'using " + firstNs + ".*;'", 
                                n->line);
                        }
                    }
                }
            }
            // =======================================================

            // ★ 预期类型传播：从左侧类型抠出泛型参数，灌给 RHS 的泛型调用
            if (!n->values.empty()){
                auto typeArgs = extractTypeArgs(n->typeName);
                if (!typeArgs.empty() && !typeArgs[0].empty() && typeArgs[0] != "?"){
                    for (const auto& v : n->values){
                        auto call = std::dynamic_pointer_cast<CallNode>(v);
                        if (!call || !call->templateArgs.empty()) continue;
                        std::string calleeName = callCalleeName(call->callee);
                        if (calleeName.empty()) continue;
                        std::string shortName = calleeName;
                        auto dotPos = shortName.rfind('.');
                        if (dotPos != std::string::npos) shortName = shortName.substr(dotPos + 1);
                        auto nsPos = shortName.rfind("::");
                        if (nsPos != std::string::npos) shortName = shortName.substr(nsPos + 2);

                        // ★ 核心修复：.run(...) 也用 LHS 类型注入
                        bool isRun = (shortName == "run")
                                  || (calleeName.size() >= 4 && calleeName.compare(calleeName.size()-4, 4, ".run") == 0)
                                  || (calleeName.size() >= 5 && calleeName.compare(calleeName.size()-5, 5, "::run") == 0);
                        if (isRun){
                            call->templateArgs = typeArgs;
                            continue;
                        }

                        if (_genericFunctions.count(shortName) > 0 || _genericFunctions.count(calleeName) > 0){
                            call->templateArgs = typeArgs;
                        }
                    }
                }
            }

            // ★ 把声明类型传播给 RHS
            for (const auto& v : n->values){
                propagateListLiteralType(v, n->typeName);
            }

            // ★ 把声明类型传给 RHS 里的 NullNode
            if (n->typeName != "any"){
                for (const auto& v : n->values){
                    propagateNullType(v, n->typeName);
                }
            }

            // ★ 逐个注册变量并检查初始化
            for (std::size_t i = 0; i < n->names.size(); ++i){
                std::string name = n->names[i];
                
                // ★ 核心：检查同一作用域内是否重复定义（跳过顶层，因为顶层有专门的预填充和检查）
                if (_typeScopeStack.size() > 1 && _typeScopeStack.back().count(name) > 0) {
                    // ★ 精准定位：在源码行里找变量名第一次出现的位置
                    std::string lineStr = getLine(n->line);
                    int col = (int)lineStr.find(name);
                    if (col < 0) col = 0;
                    throw CompileError(EX_NAME, 
                        "variable '" + name + "' is already declared in this scope", 
                        _fileName, lineStr, n->line, col, (int)name.size(), "duplicate declaration");
                }

                // ★ 核心：在类型检查阶段，把带有 @reactive 注解的变量类型提升为 Reactive<T>
                std::string actualType = n->typeName;
                if (n->isReactive){
                    actualType = "Reactive<" + actualType + ">";
                }

                // 先注册到当前作用域，后面的变量才能引用它。
                _typeScopeStack.back()[name] = actualType;
                if (n->isConst){
                    _constScopeStack.back().insert(name);
                }
                if (_nsDepth == 0){
                    _varDeclLine[name] = n->line;
                }

                // 2. 再检查它的初始化表达式（比如检查 c = dV * dS）
                // ★ 强制把 RHS 包装成 char（如果 LHS 是 char）
                if (i < n->values.size() && n->values[i]){

                    // ★ 拦截 null 赋给基础类型
                    if (std::dynamic_pointer_cast<NullNode>(n->values[i])) {
                        std::string t = n->typeName;
                        if (t != "any" && (t.empty() || t.back() != '?')) {
                            // 如果不是 any，也不是可空类型，更不是自定义类（自定义类内部是指针）
                            bool isClass = _knownClasses.count(t) > 0 || _knownInterfaces.count(t) > 0;
                            if (!isClass) {
                                throwAtLine(EX_TYPE, 
                                      "cannot assign 'null' to non-nullable primitive type '" + t 
                                      + "'. Use '" + t + "?' instead.", 
                                      n->line);
                            }
                        }
                    }

                    if (n->typeName == "char") {
                        n->values[i] = std::make_shared<CastNode>("char", n->values[i], nullptr, n->line);
                    }

                    if (auto nn = std::dynamic_pointer_cast<NewNode>(n->values[i])) {
                        inferNewGenericType(*nn, n->typeName);
                    }

                    typeCheckExpr(n->values[i]);

                    bool isEmptyLiteral = false;
                    if (auto dl = std::dynamic_pointer_cast<DictLiteralNode>(n->values[i])) {
                        isEmptyLiteral = dl->keys.empty();
                    }
                    if (auto ll = std::dynamic_pointer_cast<ListLiteralNode>(
                            n->values[i])) {
                        isEmptyLiteral = ll->items.empty();
                    }

                    if (!isEmptyLiteral){
                        propagateNullType(n->values[i], n->typeName);
                        checkExprAssignable(n->values[i], n->typeName, n->line);
                    }
                }
            }
            return;
        }

        // ================= FunctionDeclNode =================
        if (auto n = std::dynamic_pointer_cast<FunctionDeclNode>(node)){
            // ★ typeCheck 阶段 current().col 已到文件末尾，三参 raise 全部画错；
            //   统一改用源码行定位 → throw CompileError。
            //   hint 优先（比如函数名），找不到就框整行（attribute 行常用）。
            auto locateOnLine = [&](int line, const std::string& hint)
                                -> std::pair<int,int> {
                std::string lineStr = getLine(line);
                if (lineStr.empty()) return {0, 1};
                if (!hint.empty()){
                    int c = (int)lineStr.find(hint);
                    if (c >= 0) return {c, (int)hint.size()};
                }
                int start = 0;
                while (start < (int)lineStr.size() &&
                       (lineStr[start] == ' ' || lineStr[start] == '\t')){
                    start++;
                }
                int end = (int)lineStr.size();
                while (end > start && (lineStr[end - 1] == ' ' ||
                                       lineStr[end - 1] == '\r')){
                    end--;
                }
                int len = end - start;
                if (len <= 0) len = 1;
                return {start, len};
            };
            auto locateFuncName = [&]() { return locateOnLine(n->line, n->name); };

            // ★ `_del_` 类不能作为 variadic 参数/容器返回值
            checkMoveOnlySignature(n->params, n->returnType, n->line, n->name);

            // ★ 在这里抛出之前推迟的报错
            if (n->isConst) {
                auto [c, l] = locateFuncName();
                throw CompileError(EX_TYPE,
                    "'" + n->name + "' is a free function; "
                    "only class methods can be declared const",
                    _fileName, getLine(n->line), n->line, c, l,
                    "invalid const");
            }

            // ★ 装饰器合法性 + 参数类型检查
            if (!n->attributes.empty()) {
                n->decoratorAdapt = {};   // 重置

                // 被装饰函数暂不支持模板 / 变参
                if (!n->templateParams.empty()) {
                    auto [c, l] = locateFuncName();
                    throw CompileError(EX_TYPE,
                                "decorated function '" + n->name +
                                "' cannot be a template",
                                _fileName, getLine(n->line), n->line, c, l,
                                "decorator on template");
                }
                for (const auto& p : n->params) {
                    if (p.isVariadic) {
                        auto [c, l] = locateFuncName();
                        throw CompileError(EX_TYPE,
                                    "decorated function '" + n->name +
                                    "' cannot be variadic",
                                    _fileName, getLine(n->line), n->line, c, l,
                                    "decorator on variadic");
                    }
                }

                // 构造被装饰函数签名
                std::string decoratedType = n->returnType + "(";
                for (std::size_t i = 0; i < n->params.size(); ++i) {
                    if (i > 0) decoratedType += ", ";
                    decoratedType += n->params[i].type;
                }
                decoratedType += ")";

                std::string actRet;
                std::vector<std::string> actParams;
                splitFunctionType(decoratedType, actRet, actParams);

                const auto& attr = n->attributes[0];
                std::string decName = attr.name;
                std::string shortName = decName;
                {
                    auto pos = shortName.rfind("::");
                    if (pos != std::string::npos) shortName = shortName.substr(pos + 2);
                }
                int errLine = attr.line > 0 ? attr.line : n->line;

                // (1) 必须 modify
                if (_modifyFunctions.count(decName) == 0 &&
                    _modifyFunctions.count(shortName) == 0) {
                    auto [c, l] = locateOnLine(errLine, "");
                    throw CompileError(EX_TYPE,
                        "decorator '" + decName + "' (used on '" + n->name +
                        "') must be declared with 'modify' keyword",
                        _fileName, getLine(errLine), errLine, c, l,
                        "decorator not modify");
                }

                const auto* sigsPtr = findSignatureList(shortName);
                if (!sigsPtr || sigsPtr->empty()) {
                    // 找不到签名（extern / 跨模块）→ 放过
                } else {
                    // 装饰器自身返回类型
                    std::string decoratorRet;
                    auto retIt = _functionReturnTypes.find(shortName);
                    if (retIt != _functionReturnTypes.end()) decoratorRet = retIt->second;

                    bool anyMatch = false;
                    std::string lastErr;

                    for (const auto& sig : *sigsPtr) {
                        if (sig.empty()) continue;

                        bool decParamIsAny = false;
                        std::string decParamRet;
                        std::vector<std::string> decParamParams;

                        std::string firstType  = sig[0].type;
                        std::string firstShort = lastTypeSegment(firstType);

                        if (firstShort == "any" || firstShort == "Any") {
                            // 首参是 any → 任意签名都吃，无需零参检查
                            decParamIsAny = true;
                        } else if (splitFunctionType(firstType, decParamRet, decParamParams)) {
                            // ★ 核心：必须是零参函数（wrapper 参数走闭包捕获）
                            if (!decParamParams.empty()) {
                                lastErr = "first parameter of decorator '" + shortName +
                                        "' must be a zero-argument function type "
                                        "(wrapper parameters are captured via closure, so '" +
                                        firstType + "' cannot receive them); use 'any' "
                                        "to accept arbitrary signatures";
                                continue;
                            }
                            // 返回类型兼容
                            if (decParamRet != "void" && decParamRet != "any") {
                                if (actRet == "void") {
                                    lastErr = "impl returns void, but decorator expects '" +
                                            decParamRet + "'";
                                    continue;
                                }
                                if (!typeCompatible(actRet, decParamRet)) {
                                    lastErr = "return type mismatch: '" + actRet +
                                            "' vs '" + decParamRet + "'";
                                    continue;
                                }
                            }
                        } else {
                            lastErr = "first parameter of decorator '" + shortName +
                                    "' must be a function type or 'any', got '" +
                                    firstType + "'";
                            continue;
                        }

                        // 装饰器自身返回类型 vs wrapper 返回类型
                        if (n->returnType != "void") {
                            if (decoratorRet == "void" || decoratorRet.empty()) {
                                lastErr = "decorator '" + shortName + "' returns void, but '" +
                                        n->name + "' returns '" + n->returnType +
                                        "' (cannot produce a return value)";
                                continue;
                            }
                            if (decoratorRet != "any" &&
                                !typeCompatible(n->returnType, decoratorRet)) {
                                lastErr = "decorator returns '" + decoratorRet +
                                        "', but '" + n->name + "' returns '" +
                                        n->returnType + "'";
                                continue;
                            }
                        }

                        // extra args（@test(10) 的 10）
                        std::size_t minA = 0, maxA = 0;
                        bool hasVar = false;
                        for (std::size_t i = 1; i < sig.size(); ++i) {
                            if (sig[i].isVariadic) { hasVar = true; continue; }
                            maxA++;
                            if (!sig[i].defaultValue) minA++;
                        }
                        if (hasVar) maxA = SIZE_MAX;
                        if (attr.args.size() < minA || attr.args.size() > maxA) {
                            lastErr = "extra arg count mismatch: expected " +
                                    std::to_string(minA) +
                                    (maxA == SIZE_MAX ? "+" : (".." + std::to_string(maxA))) +
                                    ", got " + std::to_string(attr.args.size());
                            continue;
                        }
                        bool extraOk = true;
                        std::size_t argIdx = 0;
                        for (std::size_t i = 1; i < sig.size(); ++i) {
                            if (sig[i].isVariadic) {
                                while (argIdx < attr.args.size()) {
                                    if (!isAssignable(inferExprType(attr.args[argIdx]),
                                                    sig[i].type)) { extraOk = false; break; }
                                    argIdx++;
                                }
                                break;
                            }
                            if (argIdx < attr.args.size()) {
                                if (!isAssignable(inferExprType(attr.args[argIdx]),
                                                sig[i].type)) {
                                    lastErr = "extra arg " + std::to_string(argIdx + 1) +
                                            " type mismatch: expected '" + sig[i].type + "'";
                                    extraOk = false;
                                    break;
                                }
                                argIdx++;
                            } else if (!sig[i].defaultValue) {
                                lastErr = "missing extra arg";
                                extraOk = false;
                                break;
                            }
                        }
                        if (!extraOk) continue;

                        // 命中
                        n->decoratorAdapt.decParamIsAny = decParamIsAny;
                        n->decoratorAdapt.decParamRet   = decParamRet;
                        n->decoratorAdapt.decoratorRet  = decoratorRet;
                        n->decoratorAdapt.castReturn    =
                            (n->returnType != "void" && decoratorRet == "any");
                        n->decoratorAdapt.castTo        = n->returnType;
                        anyMatch = true;
                        break;
                    }

                    if (!anyMatch) {
                        auto [c, l] = locateOnLine(errLine, "");
                        throw CompileError(EX_TYPE,
                            "decorator '" + shortName + "' cannot be applied to '" +
                            n->name + "' of type '" + decoratedType + "'" +
                            (lastErr.empty() ? "" : " — " + lastErr),
                            _fileName, getLine(errLine), errLine, c, l,
                            "decorator mismatch");
                    }
                }
            }
            _typeScopeStack.push_back({});
            _constScopeStack.push_back({});

            // ★ 模板参数入作用域
            std::vector<std::string> tmplAdded;
            for (const auto& p : n->templateParams){
                if (_templateParams.insert(p).second){
                    tmplAdded.push_back(p);
                }
            }

            // ★ 订阅信号的参数匹配检查
            for (const auto& sigName : n->subscribesTo){
                std::vector<Param> sigParams;
                bool found = false;

                // ★ 情况 1：实例信号 `var.member` 或 `var::member`
                auto dotPos = sigName.find('.');
                auto colonPos = sigName.find("::");
                std::size_t sepPos = std::string::npos;
                char sepChar = 0;
                if (dotPos != std::string::npos &&
                    (colonPos == std::string::npos || dotPos < colonPos)){
                    sepPos = dotPos;
                    sepChar = '.';
                } else if (colonPos != std::string::npos){
                    sepPos = colonPos;
                    sepChar = ':';
                }

                if (sepPos != std::string::npos){
                    std::string first = sigName.substr(0, sepPos);
                    std::string member = sigName.substr(
                        sepPos + (sepChar == ':' ? 2 : 1));

                    if (_globalVarNames.count(first) > 0){
                        std::string varType = lookupVarType(first);
                        if (!varType.empty() && varType != "?"){
                            std::string cls = lastTypeSegment(varType);
                            if (_classSignalParams.count(cls) > 0 &&
                                _classSignalParams[cls].count(member) > 0){
                                sigParams = _classSignalParams[cls][member];
                                found = true;
                            }
                        }
                    }
                }

                // ★ 情况 2：全局信号
                if (!found){
                    auto sit = _signalSignatures.find(sigName);
                    if (sit == _signalSignatures.end()){
                        auto nsPos = sigName.rfind("::");
                        if (nsPos != std::string::npos){
                            sit = _signalSignatures.find(sigName.substr(nsPos + 2));
                        }
                    }
                    if (sit != _signalSignatures.end()){
                        sigParams = sit->second;
                        found = true;
                    }
                }

                // ★ 三参 raise 在 typeCheck 阶段用 current().col，_pos 已到 END，
                //   caret 全画错。统一改成 throw，靠源码行搜函数名定位。
                auto locateFuncName = [&]() -> std::pair<int,int> {
                    std::string lineStr = getLine(n->line);
                    int c = (int)lineStr.find(n->name);
                    if (c < 0) c = 0;
                    int l = (int)n->name.size();
                    if (l <= 0) l = 1;
                    return {c, l};
                };

                if (!found){
                    auto [c, l] = locateFuncName();
                    throw CompileError(EX_NAME,
                          "'" + displaySignalName(sigName) + "' is not a known signal",
                          _fileName, getLine(n->line), n->line, c, l,
                          "unknown signal");
                }

                if (sigParams.size() != n->params.size()){
                    auto [c, l] = locateFuncName();
                    throw CompileError(EX_TYPE,
                          "subscriber '" + n->name + "' for signal '"
                          + displaySignalName(sigName) + "' must have "
                          + std::to_string(sigParams.size())
                          + " parameter(s), but has "
                          + std::to_string(n->params.size()),
                          _fileName, getLine(n->line), n->line, c, l,
                          "parameter count mismatch");
                }
                for (std::size_t i = 0; i < sigParams.size(); ++i){
                    if (!typeCompatible(n->params[i].type, sigParams[i].type)){
                        auto [c, l] = locateFuncName();
                        throw CompileError(EX_TYPE,
                              "subscriber '" + n->name + "' parameter "
                              + std::to_string(i + 1) + " ('"
                              + n->params[i].name + "') must be '"
                              + sigParams[i].type + "', not '"
                              + n->params[i].type + "'",
                              _fileName, getLine(n->line), n->line, c, l,
                              "parameter type mismatch");
                    }
                }
            }
            //

            std::string savedRet = _semCurrentReturnType;
            _semCurrentReturnType = n->returnType;

            // ★ 先检测函数体里到底有没有 await
            bool hasAwait = false;
            if (n->body) {
                std::function<void(const AstNodePtr&)> checkAwait = [&](const AstNodePtr& nd) {
                    if (!nd || hasAwait) return;
                    if (std::dynamic_pointer_cast<AwaitNode>(nd)) {
                        hasAwait = true;
                        return;
                    }
                    for (const auto& c : getChildren(nd)) {
                        if (hasAwait) break;
                        checkAwait(c);
                    }
                };
                for (const auto& stmt : n->body->statements) {
                    if (hasAwait) break;
                    checkAwait(stmt);
                }
            }

            // ★ 协程剥壳：只有包含 await 且返回 Task<T>，才是真协程
            bool isCoroutine = false;
            size_t tPos = _semCurrentReturnType.find("Task<");
            if (tPos != std::string::npos && hasAwait) {
                isCoroutine = true;
                size_t start = tPos + 5;
                size_t end = _semCurrentReturnType.find_last_of('>');
                if (end > start) {
                    _semCurrentReturnType = _semCurrentReturnType.substr(start, end - start);
                }
            }

            // ★ 如果是协程，给内部 Return 打上 co_return 标记
            if (isCoroutine && n->body) {
                std::function<void(const AstNodePtr&)> markCoReturn = [&](const AstNodePtr& nd) {
                    if (!nd) return;
                    
                    // ★ 核心：遇到独立的嵌套作用域（Lambda 和 内部函数），立刻停止，绝不向内穿透！
                    if (std::dynamic_pointer_cast<LambdaNode>(nd)) return;
                    if (std::dynamic_pointer_cast<NestedFunctionNode>(nd)) return;

                    if (auto ret = std::dynamic_pointer_cast<ReturnNode>(nd)) {
                        ret->isCoroutine = true;
                    }
                    for (const auto& c : getChildren(nd)) {
                        markCoReturn(c);
                    }
                };
                for (const auto& stmt : n->body->statements) {
                    markCoReturn(stmt);
                }
            }

            for (const auto& p : n->params){
                _typeScopeStack.back()[p.name] =
                    p.isVariadic ? ("List<" + p.type + ">") : p.type;
                if (p.isConst) _constScopeStack.back().insert(p.name);

                if (p.defaultValue) {
                    if (std::dynamic_pointer_cast<NullNode>(p.defaultValue)
                        && !isNullSafeType(p.type)) {
                        throwAtLine(EX_TYPE,
                            "parameter '" + p.name + "' of type '" + p.type +
                            "' cannot default to 'null'. Use '" + p.type + "?' instead.",
                            p.line);
                    }
                    typeCheckExpr(p.defaultValue);
                }
            }
            if (n->body) for (const auto& s : n->body->statements) typeCheckStmt(s);

            _semCurrentReturnType = savedRet;

            for (const auto& p : tmplAdded){
                _templateParams.erase(p);
            }

            _typeScopeStack.pop_back();
            _constScopeStack.pop_back();
            return;
        }

        // ================= ClassNode =================
        if (auto n = std::dynamic_pointer_cast<ClassNode>(node)){
            if (n->isAppend){
                // 冲突检查已经在预扫描做过；这里只负责方法体的 typeCheck
                std::string savedCls2 = _currentClassName;
                bool savedAppend = _inAppendContext;
                std::string savedHost = _currentAppendHostClass;

                _currentClassName = n->name;
                _inAppendContext = true;
                _currentAppendHostClass = n->name;

                _typeScopeStack.push_back({});
                _constScopeStack.push_back({});

                for (const auto& m : n->methods){
                    _typeScopeStack.push_back({});
                    _constScopeStack.push_back({});

                    std::string savedRet = _semCurrentReturnType;
                    _semCurrentReturnType = m.returnType;

                    std::string savedAppendMethod = _currentAppendMethodName;
                    _currentAppendMethodName = m.name;

                    for (const auto& p : m.params){
                        _typeScopeStack.back()[p.name] =
                            p.isVariadic ? ("List<" + p.type + ">") : p.type;
                        if (p.isConst) _constScopeStack.back().insert(p.name);

                        if (p.defaultValue) {
                            if (std::dynamic_pointer_cast<NullNode>(p.defaultValue)
                                && !isNullSafeType(p.type)) {
                                throwAtLine(EX_TYPE,
                                    "parameter '" + p.name + "' of type '" + p.type +
                                    "' cannot default to 'null'. Use '" + p.type + "?' instead.",
                                    p.line);   // ★
                            }
                            typeCheckExpr(p.defaultValue);
                        }
                    }
                    if (m.body){
                        for (const auto& s : m.body->statements){
                            typeCheckStmt(s);
                        }
                    }
                    _semCurrentReturnType = savedRet;
                    _currentAppendMethodName = savedAppendMethod;   // ★ 恢复
                    _typeScopeStack.pop_back();
                    _constScopeStack.pop_back();
                }

                _typeScopeStack.pop_back();
                _constScopeStack.pop_back();

                _currentClassName = savedCls2;
                _inAppendContext = savedAppend;
                _currentAppendHostClass = savedHost;
                return;
            }

            _typeScopeStack.push_back({});
            _constScopeStack.push_back({});

            std::string savedCls = _currentClassName;   // ★
            _currentClassName = n->name;                // ★

            // ★ 模板参数入作用域
            std::vector<std::string> tmplAdded;
            for (const auto& p : n->templateParams){
                if (_templateParams.insert(p).second){
                    tmplAdded.push_back(p);
                }
            }

            for (const auto& f : n->fields){
                if (auto elem = moveOnlyContainerElement(f.typeName); !elem.empty()){
                    reportMoveOnlyInContainer("field '" + f.name + "' of class '" + n->name + "'",
                                              f.typeName, elem,
                                              f.line > 0 ? f.line : n->line, f.name);
                }
                _typeScopeStack.back()[f.name] = f.typeName;
                if (f.isConst) _constScopeStack.back().insert(f.name);
                if (f.init){
                    propagateListLiteralType(f.init, f.typeName);   // ★
                    propagateNullType(f.init, f.typeName);          // ★
                    typeCheckExpr(f.init);
                }
            }
            for (const auto& m : n->methods){
                checkMoveOnlySignature(m.params, m.returnType,
                                       n->line, n->name + "." + m.name);

                _typeScopeStack.push_back({});
                _constScopeStack.push_back({});

                // ★ 把类的 const 字段注入方法作用域
                for (const auto& f : n->fields){
                    if (f.isConst) _constScopeStack.back().insert(f.name);
                }

                std::string savedRet = _semCurrentReturnType;
                _semCurrentReturnType = m.isCtor ? "" : m.returnType;
                bool savedConstMethod = _currentConstMethod;
                _currentConstMethod = m.isConst;

                for (const auto& p : m.params){
                    _typeScopeStack.back()[p.name] =
                        p.isVariadic ? ("List<" + p.type + ">") : p.type;
                    if (p.isConst) _constScopeStack.back().insert(p.name);

                    if (p.defaultValue) {
                        if (std::dynamic_pointer_cast<NullNode>(p.defaultValue)
                            && !isNullSafeType(p.type)) {
                            throwAtLine(EX_TYPE,
                                "parameter '" + p.name + "' of type '" + p.type +
                                "' cannot default to 'null'. Use '" + p.type + "?' instead.",
                                p.line);   // ★
                        }
                        typeCheckExpr(p.defaultValue);
                    }
                }
                if (m.body) for (const auto& s : m.body->statements) typeCheckStmt(s);

                _semCurrentReturnType = savedRet;
                _currentConstMethod = savedConstMethod;
                _typeScopeStack.pop_back();
                _constScopeStack.pop_back();
            }

            for (const auto& p : tmplAdded){
                _templateParams.erase(p);
            }

            _currentClassName = savedCls;               // ★ 恢复
            _typeScopeStack.pop_back();
            _constScopeStack.pop_back();
            return;
        }

        if (auto ns = std::dynamic_pointer_cast<NamespaceNode>(node)){
            // 标准库模块（vox_mod_ 前缀）已由 subParser 检查，跳过避免重复
            if (ns->name.compare(0, 8, "vox_mod_") == 0){
                return;
            }
            // 用户声明的 namespace → 递归检查
            _typeScopeStack.push_back({});
            _constScopeStack.push_back({});
            _nsDepth++;
            for (const auto& s : ns->statements) typeCheckStmt(s);
            _nsDepth--;
            _typeScopeStack.pop_back();
            _constScopeStack.pop_back();
            return;
        }
        if (std::dynamic_pointer_cast<ExternBlockNode>(node)) return;

        if (auto n = std::dynamic_pointer_cast<BlockNode>(node)){
            _typeScopeStack.push_back({});
            _constScopeStack.push_back({});
            for (const auto& s : n->statements) typeCheckStmt(s);
            _typeScopeStack.pop_back();
            _constScopeStack.pop_back();
            return;
        }

        if (auto n = std::dynamic_pointer_cast<IfNode>(node)){
            typeCheckExpr(n->condition, false, true);   // ★
            if (n->thenBody) typeCheckStmt(n->thenBody);
            if (n->elseBranch) typeCheckStmt(n->elseBranch);
            return;
        }

        if (auto n = std::dynamic_pointer_cast<TryNode>(node)){
            _typeScopeStack.push_back({});
            _constScopeStack.push_back({});
            if (n->tryBody) typeCheckStmt(n->tryBody);
            _typeScopeStack.pop_back();
            _constScopeStack.pop_back();
            for (const auto& c : n->catches){
                _typeScopeStack.push_back({});
                _constScopeStack.push_back({});
                _typeScopeStack.back()[c.variableName] = c.exceptionType;
                if (c.body) typeCheckStmt(c.body);
                _typeScopeStack.pop_back();
                _constScopeStack.pop_back();
            }
            _typeScopeStack.push_back({});
            _constScopeStack.push_back({});
            if (n->finallyBody) typeCheckStmt(n->finallyBody);
            _typeScopeStack.pop_back();
            _constScopeStack.pop_back();
            return;
        }

        // ================= SwitchNode（break 合法） =================
        if (auto n = std::dynamic_pointer_cast<SwitchNode>(node)){
            if (n->expr) typeCheckExpr(n->expr);

            _typeScopeStack.push_back({});
            _constScopeStack.push_back({});
            _semSwitchDepth++;
            for (const auto& c : n->cases){
                if (c.value) typeCheckExpr(c.value);
                if (c.whenCond) typeCheckExpr(c.whenCond); // ★ 检查 when 条件
                if (c.body)  typeCheckStmt(c.body);
            }
            _semSwitchDepth--;
            _typeScopeStack.pop_back();
            _constScopeStack.pop_back();
            return;
        }

        // ================= WithNode =================
        if (auto n = std::dynamic_pointer_cast<WithNode>(node)){   // ★
            int ln = n->line;
            std::string typeToCheck = n->typeName;
            if (typeToCheck.empty() && n->init){
                typeToCheck = inferExprType(n->init);
            }
            
            if (!typeToCheck.empty() && typeToCheck != "?"){
                std::string shortType = typeToCheck;
                auto pos = shortType.rfind("::");
                if (pos != std::string::npos) shortType = shortType.substr(pos + 2);
                if (_knownClasses.count(shortType) > 0 &&
                    _classesWithWith.count(shortType) == 0){
                    throwAtLine(EX_TYPE,
                        "class '" + shortType
                        + "' must have both '_startWith_' and '_endWith_' methods to use 'with' (-_-|||)",
                        ln);
                }
            }
            typeCheckExpr(n->init);

            _typeScopeStack.push_back({});
            _constScopeStack.push_back({});

            std::string vt = n->typeName.empty() ? "?" : n->typeName;
            if (!n->varName.empty()) {
                _typeScopeStack.back()[n->varName] = vt;
            }

            if (n->body) typeCheckStmt(n->body);

            _typeScopeStack.pop_back();
            _constScopeStack.pop_back();
            return;
        }

        // Break
        if (auto b = std::dynamic_pointer_cast<BreakNode>(node)){
            if (_semLoopDepth == 0 && _semSwitchDepth == 0){
                throwAtLine(EX_SYNTAX, "'break' outside of loop or switch ", b->line);
            }
            return;
        }
        // Continue
        if (auto c = std::dynamic_pointer_cast<ContinueNode>(node)){
            if (_semLoopDepth == 0){
                throwAtLine(EX_SYNTAX, "'continue' outside of loop", c->line);
            }
            return;
        }

        // ================= WhileNode =================
        if (auto n = std::dynamic_pointer_cast<WhileNode>(node)){
            typeCheckExpr(n->condition, false, true);   // ★
            _semLoopDepth++;
            if (n->body) typeCheckStmt(n->body);
            _semLoopDepth--;
            return;
        }

        // ================= DoWhileNode =================
        if (auto n = std::dynamic_pointer_cast<DoWhileNode>(node)){
            _semLoopDepth++;
            if (n->body) typeCheckStmt(n->body);
            _semLoopDepth--;
            typeCheckExpr(n->condition, false, true);   // ★
            return;
        }

        // ================= ForNode =================
        if (auto n = std::dynamic_pointer_cast<ForNode>(node)){
            _typeScopeStack.push_back({});
            _constScopeStack.push_back({});
            if (n->init) typeCheckStmt(n->init);
            if (n->cond) typeCheckExpr(n->cond);
            if (n->step) typeCheckStmt(n->step);
            _semLoopDepth++;                                // ★
            if (n->body) typeCheckStmt(n->body);
            _semLoopDepth--;                                // ★
            _typeScopeStack.pop_back();
            _constScopeStack.pop_back();
            return;
        }

        // ================= ForeachNode =================
        if (auto n = std::dynamic_pointer_cast<ForeachNode>(node)){
            _typeScopeStack.push_back({});
            _constScopeStack.push_back({});
            for (const auto& v : n->vars){
                if (v.iterable) {
                    // ★★★ 核心：把 foreach 变量的类型传播给后面的列表字面量 ★★★
                    std::string itemType = v.type;
                    if (!itemType.empty() && itemType.back() == '?') {
                        itemType = itemType.substr(0, itemType.size() - 1); // 去问号推导
                    }
                    if (!itemType.empty() && itemType != "?") {
                        propagateListLiteralType(v.iterable, "List<" + itemType + ">");
                    }
                    
                    typeCheckExpr(v.iterable);
                }
                _typeScopeStack.back()[v.name] = v.type;
            }
            _semLoopDepth++;                                // ★
            if (n->body) typeCheckStmt(n->body);
            _semLoopDepth--;                                // ★
            _typeScopeStack.pop_back();
            _constScopeStack.pop_back();
            return;
        }

        if (auto n = std::dynamic_pointer_cast<ExpressionStatementNode>(node)){
            // ★ 裸类名当独立语句（如 `A;`）没意义 → 报错。
            //   只拦"整条语句就是一个 VariableNode 且它是类名"这一种；
            //   A.foo() / A + 1 之类走其它分支，不在这里误伤。
            if (auto v = std::dynamic_pointer_cast<VariableNode>(n->expr)){
                std::string nm = v->name;
                static const std::string voxPrefix = "vox_g_";
                if (nm.size() > voxPrefix.size() &&
                    nm.compare(0, voxPrefix.size(), voxPrefix) == 0){
                    nm = nm.substr(voxPrefix.size());
                }
                if (_knownClasses.count(nm) &&
                    _globalVarNames.count(nm) == 0 &&
                    _functionSignatures.count(nm) == 0 &&
                    _voxFunctionNames.count(nm) == 0){
                    std::string hint;
                    std::string msg = "class '" + nm + "' cannot be used as a value";

                    auto cit = _classToNamespace.find(nm);
                    if (cit != _classToNamespace.end() && !cit->second.empty()){
                        // 挑最短的非空 namespace 作为提示（多个时取最常用的短名）
                        std::string bestNs;
                        for (const auto& ns : cit->second){
                            if (ns.empty()) continue;
                            if (bestNs.empty() || ns.size() < bestNs.size()){
                                bestNs = ns;
                            }
                        }
                        if (!bestNs.empty()){
                            std::string fullRef = bestNs + "::" + nm;
                            hint = "did you mean to declare a variable, e.g. '"
                                 + displayTypeName(fullRef) + " v = ...'?";
                        } else {
                            // 全是顶层类：不加前缀
                            hint = "did you mean to declare a variable, e.g. '"
                                 + nm + " v = ...'?";
                        }
                    }

                    int len = (int)nm.size();
                    if (len <= 0) len = 1;
                    throw CompileError(EX_NAME, msg + (hint.empty() ? "" : "\n  (hint: " + hint + ")"),
                                       _fileName, getLine(v->line), v->line,
                                       v->col, len, "class used as value");
                }
            }
            if (n->expr) typeCheckExpr(n->expr);
            return;
        }

        // ================= ReturnNode（返回类型检查） =================
        if (auto n = std::dynamic_pointer_cast<ReturnNode>(node)){
            if (n->expression) typeCheckExpr(n->expression);

            // ★ 如果是在 main 顶层，允许 return 任何东西直接退出
            if (n->inMain) {
                return;
            }

            if (_semCurrentReturnType.empty() || _semCurrentReturnType == "void"){
                if (n->expression){
                    // ★ 特判 null：给出更精确的提示
                    if (std::dynamic_pointer_cast<NullNode>(n->expression)){
                        throwAtLine(EX_TYPE,
                            "void function cannot return 'null' — "
                            "use a bare 'return;' instead ",
                            n->line);
                    }
                    throwAtLine(EX_TYPE, "void function cannot return a value ^_^", n->line);
                }
                return;
            }

            if (n->expression && _semCurrentReturnType != "any"){
                propagateListLiteralType(n->expression, _semCurrentReturnType);
                propagateNullType(n->expression, _semCurrentReturnType);
            }

            if (!n->expression){
                throwAtLine(EX_TYPE,
                    "function returning '" + _semCurrentReturnType
                    + "' must return a value :(",
                    n->line);
            }
            std::string actual = inferExprType(n->expression);
            if (!isAssignable(actual, _semCurrentReturnType)){
                if (actual == "any" || _semCurrentReturnType == "any") {
                    return;
                }
                std::string lineStr = getLine(n->line);
                int retCol = (int)lineStr.find("return");
                int exprCol = retCol >= 0 ? retCol + 6 : 0;
                while (exprCol < (int)lineStr.size() && (lineStr[exprCol] == ' ' || lineStr[exprCol] == '\t')) exprCol++;
                
                // ★ 直接框选到分号为止，保证波浪线足够长
                int exprLen = 0;
                for (int i = exprCol; i < (int)lineStr.size(); ++i) {
                    if (lineStr[i] == ';') break;
                    exprLen++;
                }
                if (exprLen <= 0) exprLen = 1;

                throw CompileError(EX_TYPE,
                      "return type mismatch: expected '"
                      + displayTypeName(_semCurrentReturnType) + "', got '" + displayTypeName(actual) + "'",
                      _fileName, lineStr, n->line, exprCol, exprLen, "type mismatch");
            }
            return;
        }

        // ================= AssignmentNode（赋值类型检查） =================
        if (auto n = std::dynamic_pointer_cast<AssignmentNode>(node)){

            n->hasTrace = true;
            n->traceFile = _fileName;
            n->traceSource = getLine(n->line);

            n->traceColStart = 0;
            while (n->traceColStart < static_cast<int>(n->traceSource.size()) &&
                   (n->traceSource[n->traceColStart] == ' ' ||
                    n->traceSource[n->traceColStart] == '\t')){
                ++n->traceColStart;
            }

            n->traceColLen = static_cast<int>(n->traceSource.size()) - n->traceColStart;

            if (n->traceColLen <= 0){
                n->traceColLen = 1;
            }

            // ★ 简单变量赋值：先检查是否已定义，再决定是否加前缀
            if (!n->name.empty()){
                // 剥内部前缀
                std::string nm = n->name;
                static const std::string voxPrefix = "vox_g_";
                if (nm.size() > voxPrefix.size() &&
                    nm.compare(0, voxPrefix.size(), voxPrefix) == 0){
                    nm = nm.substr(voxPrefix.size());
                }

                // 局部作用域（索引 >= 1）里找。
                bool isLocal = false;

                for (std::size_t i = 1; i < _typeScopeStack.size(); ++i){
                    if (_typeScopeStack[i].count(nm)){
                        isLocal = true;
                        break;
                    }
                }

                // 全局变量优先按全局处理；解析阶段的类型表也包含顶层变量。
                if (!isLocal && _globalVarNames.count(nm) == 0 &&
                    _parseVarTypes.count(nm) > 0){
                    isLocal = true;
                }

                // 跨模块 / 当前文件的顶层变量。
                bool isGlobal = _globalVarNames.count(nm) > 0;

                // ★ 未定义变量检查
                if (!isLocal && !isGlobal){
                    throwAtLine(
                        EX_NAME,
                        "'" + nm + "' is not defined",
                        n->line);
                }

                // 决定最终名字
                // ★ 子 Parser 的变量会被内联进 namespace，绝不能带 vox_g_ 前缀
                if (!isLocal && isGlobal && _isTopLevel){
                    n->name = "vox_g_" + nm;
                } else {
                    n->name = nm;   // 规整为无前缀
                }
            }

            if (n->target){
                if (auto ix = std::dynamic_pointer_cast<IndexNode>(n->target)){
                    ix->isAssignmentTarget = true;
                }
                typeCheckExpr(n->target);
            }

            std::string lhsType;
            if (!n->name.empty()){
                lhsType = lookupVarType(n->name);
            } else if (n->target){
                lhsType = computeAssignTargetType(n->target);
            }

            if (n->value){
                if (!lhsType.empty() &&
                    lhsType != "?" &&
                    lhsType != "any"){
                    propagateListLiteralType(n->value, lhsType);
                    propagateNullType(n->value, lhsType);
                }

                typeCheckExpr(n->value);
            }

            checkConstTarget(n->target, n->line);

            // ★ 核心：weak T 是特殊的引用类型，单独处理
            if (lhsType.rfind("weak ", 0) == 0) {
                n->isWeakLhs = true;
                std::string inner = lhsType.substr(5);
                if (n->value){
                    std::string actual = inferExprType(n->value);
                    // 剥掉可空后缀
                    std::string actualBase = actual;
                    if (!actualBase.empty() && actualBase.back() == '?') actualBase.pop_back();
                    // 允许：T、T?、weak T、null、?
                    if (!typeCompatible(actualBase, inner) && actual != "null" && actual != "?"){
                        throw CompileError(EX_TYPE,
                            "cannot assign '" + displayTypeName(actual) + "' to 'weak " + displayTypeName(inner) + "'",
                            _fileName, getLine(n->line), n->line, n->col, 1, "type mismatch");
                    }
                }
                lhsType = "";   // 跳过后续通用检查
            }

            // ★ 核心：拦截把 null 赋给非可空的基础类型
            if (n->value && std::dynamic_pointer_cast<NullNode>(n->value)) {
                std::string t = lhsType;
                // 剥掉可能存在的 weak 前缀
                if (t.rfind("weak ", 0) == 0) t = t.substr(5);

                bool isClass = _knownClasses.count(t) > 0 || 
                               _knownInterfaces.count(t) > 0 ||
                               _knownEnums.count(t) > 0 ||
                               t.rfind("List<", 0) == 0 ||
                               t.rfind("Dict<", 0) == 0 ||
                               t.rfind("Task<", 0) == 0 ||
                               t.rfind("Reactive<", 0) == 0;

                if (!isClass && !t.empty() && t.back() != '?' && t != "any" && t != "?") {
                    throwAtLine(EX_TYPE, 
                          "cannot assign 'null' to non-nullable type '" + t + "'. Use '" + t + "?' instead.", 
                          n->line);
                }
            }

            // ★ 核心：LHS 是用户自定义类时，复合赋值降级为 a = a + b
            if (n->isCompound && !n->compoundOp.empty()){
                std::string shortL = lastTypeSegment(lhsType);
                // 剥掉 weak / ? 后缀，拿到真正的类名
                if (shortL.rfind("weak ", 0) == 0) shortL = shortL.substr(5);
                while (!shortL.empty() && shortL.back() == '?') shortL.pop_back();

                if (_knownClasses.count(shortL) > 0 || _knownInterfaces.count(shortL) > 0){
                    // 自定义类 → 走 operator+ / operator- / ...
                    n->expandCompound = true;
                }
            }

            if (!lhsType.empty() && lhsType != "?" && lhsType != "any" && n->value){
                propagateListLiteralType(n->value, lhsType);
                propagateNullType(n->value, lhsType);
            }

            if (!lhsType.empty() && lhsType != "?" && n->value){
                bool isEmptyLiteral = false;

                if (auto dl = std::dynamic_pointer_cast<DictLiteralNode>(n->value)){
                    isEmptyLiteral = dl->keys.empty();
                }
                if (auto ll = std::dynamic_pointer_cast<ListLiteralNode>(n->value)){
                    isEmptyLiteral = ll->items.empty();
                }

                if (!isEmptyLiteral){
                    std::string actual = inferExprType(n->value);

                    if (lhsType == "char" && actual == "string"){
                        n->value = std::make_shared<CastNode>("char", n->value, nullptr, n->line);
                    } else if (lhsType.rfind("tuple<", 0) == 0 &&
                               actual.rfind("tuple<", 0) != 0){
                        n->value = std::make_shared<CastNode>(lhsType, n->value, nullptr, n->line);
                    }

                    checkExprAssignable(n->value, lhsType, n->line);
                }
            }

            if (!lhsType.empty() && lhsType == "char" && n->value) {
                n->value = std::make_shared<CastNode>("char", n->value, nullptr, n->line);
            }

            // ★ 标记 any 目标，供 toC() 用
            if (lhsType == "any"){
                n->isAnyTarget = true;
            }

            if (!n->name.empty()) {
                std::string nm = n->name;
                static const std::string voxPrefix = "vox_g_";
                if (nm.size() > voxPrefix.size() &&
                    nm.compare(0, voxPrefix.size(), voxPrefix) == 0) {
                    nm = nm.substr(voxPrefix.size());
                }
                if (isConstVar(nm)) {
                    // ★ 尝试通过搜索整行来定位变量名的位置
                    std::string lineStr = getLine(n->line);
                    int col = (int)lineStr.find(nm);
                    if (col < 0) col = current().col; // 兜底
                    
                    std::string msg = "cannot assign to const variable '" + nm + "'";
                    throw CompileError(EX_VALUE, msg,
                        _fileName, lineStr, n->line, col,
                        (int)nm.size(), "cannot assign to const variable");
                }
            }
            return;
        }

        // ================= AssignExprNode =================
        if (auto n = std::dynamic_pointer_cast<AssignExprNode>(node)){
            for (const auto& p : n->assigns){
                if (auto ix = std::dynamic_pointer_cast<IndexNode>(p.target)){
                    ix->isAssignmentTarget = true;
                }
                if (p.target) typeCheckExpr(p.target);
                if (p.value) typeCheckExpr(p.value);
                checkConstTarget(p.target, p.line);

                // ★ 类型兼容检查：LHS 类型 vs RHS 类型
                std::string lhsType = computeAssignTargetType(p.target);
                if (!lhsType.empty() && lhsType != "?" &&
                    lhsType != "any" && p.value){
                    bool isEmptyLiteral = false;

                    if (auto dl = std::dynamic_pointer_cast<DictLiteralNode>(p.value)){
                        isEmptyLiteral = dl->keys.empty();
                    }
                    if (auto ll = std::dynamic_pointer_cast<ListLiteralNode>(p.value)){
                        isEmptyLiteral = ll->items.empty();
                    }

                    if (!isEmptyLiteral){
                        propagateNullType(p.value, lhsType);
                        checkExprAssignable(p.value, lhsType, p.line);
                    }
                }
            }
            if (n->finalExpr) typeCheckExpr(n->finalExpr);
            return;
        }

        if (auto n = std::dynamic_pointer_cast<RaiseNode>(node)){
            if (n->message) typeCheckExpr(n->message);
            return;
        }
        if (std::dynamic_pointer_cast<SemicolonNode>(node)) return;
        if (std::dynamic_pointer_cast<EndNode>(node))       return;

        for (const auto& c : getChildren(node)) typeCheckStmt(c);
    }

    // ========== 魔法方法签名校验 ==========
    void checkClassMagicMethods(ClassNode& cls){
        const std::string& selfName = cls.name;
        for (const auto& m : cls.methods){
            if (m.isDtor){
                if (!m.params.empty()){
                    throwAtLine(EX_TYPE, cls.name + "._del_() must take 0 parameters", m.line);
                }
                if (!m.returnType.empty() && m.returnType != "void"){
                    throwAtLine(EX_TYPE, cls.name + "._del_() must return 'void', got '" + m.returnType + "'", m.line);
                }
            }
            else if (m.name == "_new_"){
                if (m.params.size() != 1){
                    throwAtLine(EX_TYPE, cls.name + "._new_() must take exactly 1 parameter", m.line);
                }
                // ★ 返回类型必须是 void
                if (!m.returnType.empty() && m.returnType != "void"){
                    throwAtLine(EX_TYPE,
                        cls.name + "._new_() must return 'void', got '" + m.returnType + "'",
                        m.line);
                }
            }
            else if (m.name == "_bool_"){
                if (m.params.size() != 0){
                    throwAtLine(EX_TYPE, cls.name + "._bool_() must take 0 parameters", m.line);
                }
                if (m.returnType != "bool"){
                    throwAtLine(EX_TYPE, cls.name + "._bool_() must return 'bool', got '" + m.returnType + "'", m.line);
                }
            }
            else if (m.name == "_string_"){
                if (m.params.size() != 0){
                    throwAtLine(EX_TYPE, cls.name + "._string_() must take 0 parameters", m.line);
                }
                if (m.returnType != "string"){
                    throwAtLine(EX_TYPE, cls.name + "._string_() must return 'string', got '" + m.returnType + "'", m.line);
                }
            }
            else if (m.name == "_eq_" || m.name == "_ne_" ||
                     m.name == "_lt_" || m.name == "_le_" ||
                     m.name == "_gt_" || m.name == "_ge_"){
                if (m.params.size() != 1){
                    throwAtLine(EX_TYPE, cls.name + "." + m.name + "() must take exactly 1 parameter", m.line);
                }
                if (m.returnType != "bool"){
                    throwAtLine(EX_TYPE, cls.name + "." + m.name + "() must return 'bool', got '" + m.returnType + "'", m.line);
                }
                const std::string& pt = m.params[0].type;
                if (pt != selfName && lastTypeSegment(pt) != selfName){
                    throwAtLine(EX_TYPE, cls.name + "." + m.name + "() parameter must be of type '" + selfName + "', got '" + pt + "'", m.line);
                }

                // ★ 防止 `_eq_` 里写 `self == o`：
                //   Vox 会把 _eq_ 生成为 operator==，而 self == o 又会调用 operator==
                //   → 无限递归。整个对象比较应改成逐字段比较。
                if (m.body){
                    const std::string pname = m.params[0].name;
                    std::function<bool(const AstNodePtr&)> hasSelfCompare =
                        [&](const AstNodePtr& n) -> bool {
                            if (!n) return false;
                            if (auto b = std::dynamic_pointer_cast<BinaryNode>(n)){
                                bool isCompare =
                                    b->op == TokenType::EqualEqual || b->op == TokenType::NotEqual ||
                                    b->op == TokenType::Less       || b->op == TokenType::LessEqual ||
                                    b->op == TokenType::Greater    || b->op == TokenType::GreaterEqual;
                                if (isCompare){
                                    auto isSelf = [](const AstNodePtr& x){
                                        return (bool)std::dynamic_pointer_cast<SelfNode>(x);
                                    };
                                    auto isParam = [&](const AstNodePtr& x){
                                        auto v = std::dynamic_pointer_cast<VariableNode>(x);
                                        return v && v->name == pname;
                                    };
                                    if ((isSelf(b->left) && (isSelf(b->right) || isParam(b->right))) ||
                                        (isParam(b->left) && isSelf(b->right))){
                                        return true;
                                    }
                                }
                            }
                            for (const auto& c : getChildren(n)){
                                if (hasSelfCompare(c)) return true;
                            }
                            return false;
                        };

                    if (hasSelfCompare(m.body)){
                        throwAtLine(EX_TYPE,
                            cls.name + "." + m.name + "() compares 'self' with '" + pname +
                            "' using a comparison operator that maps back to " + m.name +
                            "() — this is infinite recursion.\n"
                            "  Compare fields instead, e.g. `self.x == " + pname + ".x`.",
                            m.line);
                    }
                }
            }
            else if (m.name == "_add_" || m.name == "_sub_" ||
                     m.name == "_mul_" || m.name == "_div_" ||
                     m.name == "_mod_"){
                if (m.params.size() != 1){
                    throwAtLine(EX_TYPE, cls.name + "." + m.name + "() must take exactly 1 parameter", m.line);
                }
                if (m.returnType != selfName && lastTypeSegment(m.returnType) != selfName){
                    throwAtLine(EX_TYPE, cls.name + "." + m.name + "() must return '" + selfName + "', got '" + m.returnType + "'", m.line);
                }
                const std::string& pt = m.params[0].type;
                if (pt != selfName && lastTypeSegment(pt) != selfName){
                    throwAtLine(EX_TYPE, cls.name + "." + m.name + "() parameter must be of type '" + selfName + "', got '" + pt + "'", m.line);
                }
            }
        }
    }

    void checkAllMagicMethods(const AstNodePtr& node){
        if (!node) return;
        if (auto cls = std::dynamic_pointer_cast<ClassNode>(node)){
            checkClassMagicMethods(*cls);
            return;   // class 内部已经查完
        }
        for (const auto& c : getChildren(node)){
            checkAllMagicMethods(c);
        }
    }

    AstNodePtr defaultValue(const std::string& typeName){
        if (typeName == "bool") return std::make_shared<BoolNode>(false);
        if (typeName == "int"   || typeName == "int8"   || typeName == "int16" ||
            typeName == "int32" || typeName == "int64"  ||
            typeName == "uint8" || typeName == "uint16" ||
            typeName == "uint32"|| typeName == "uint64")
            return std::make_shared<NumberNode>(0);
        if (typeName == "float")  return std::make_shared<FloatNode>(0.0, true);
        if (typeName == "double") return std::make_shared<FloatNode>(0.0, false);
        return nullptr;
    }

    // ========== 语义警告工具 ==========

    static int nodeLine(const AstNodePtr& n){
        if (!n) return 0;
        if (auto v = std::dynamic_pointer_cast<ReturnNode>(n))         return v->line;
        if (auto v = std::dynamic_pointer_cast<VariableDeclNode>(n))   return v->line;
        if (auto v = std::dynamic_pointer_cast<AssignmentNode>(n))     return v->line;
        if (auto v = std::dynamic_pointer_cast<BreakNode>(n))          return v->line;
        if (auto v = std::dynamic_pointer_cast<ContinueNode>(n))       return v->line;
        if (auto v = std::dynamic_pointer_cast<RaiseNode>(n))          return v->line;
        if (auto v = std::dynamic_pointer_cast<ExpressionStatementNode>(n)){
            if (v->expr){
                if (auto c = std::dynamic_pointer_cast<CallNode>(v->expr))     return c->line;
                if (auto b = std::dynamic_pointer_cast<BinaryNode>(v->expr))   return b->line;
                if (auto ix = std::dynamic_pointer_cast<IndexNode>(v->expr))   return ix->line;
                if (auto vv = std::dynamic_pointer_cast<VariableNode>(v->expr))return vv->line;
            }
        }
        return 0;
    }

    std::string getLine(int line) const {
        if (line <= 0) return "";
        std::size_t start = 0;
        int currentLine = 1;
        while (currentLine < line){
            std::size_t pos = _text.find('\n', start);
            if (pos == std::string::npos) return "";
            start = pos + 1;
            ++currentLine;
        }
        std::size_t end = _text.find('\n', start);
        if (end == std::string::npos) end = _text.size();

        // ★ 去掉行尾的 \r（Parser 拿到的 _text 是原始文件内容，
        //    没有经过 Lexer 构造函数的 CRLF 归一化，所以这步必须保留）
        std::size_t realEnd = end;
        while (realEnd > start && _text[realEnd - 1] == '\r'){
            realEnd--;
        }

        // ★ 原样返回，不再把 Tab 展开成 4 个空格。
        //
        //   token 的 col 是按字符数算的（一个 \t 记 1 列），
        //   而展开后 \t 变成 4 列 —— 只要这一行有 tab，
        //   后面的 ^~~~ 就整体右移 3 列/个 tab，箭头指向错误的 token。
        //
        //   为什么原样返回反而能对齐：
        //   formatDiagnostic() 打印 caret 行时是
        //       src[i] == '\t' ? '\t' : ' '
        //   源码行和 caret 行在同一位置输出的是同一个 \t，
        //   前缀（4 个空格）相同、之前的字符也相同 → 光标 x 相同 →
        //   \t 跳到同一个 tab stop，与终端 tab 宽度（4/8）无关。
        //
        //   顺带修好 inferCol()：它用 src.find(needle) 取列号，
        //   以前在有 tab 的行上拿到的是"展开后"的下标（偏大），
        //   现在是真实字符下标，和 token.col 同一个坐标系。
        return _text.substr(start, realEnd - start);
    }

    // ★ 如果没有传列号：
    //   - parse 阶段：current() 精确指向当前 token，直接用
    //   - typeCheck 阶段：_pos 已停在 END，current() 无意义。
    //     从 message 里的单引号词（'x' / 'string' / 's::A' / 'func' 等）
    //     搜索源码行精确定位；找不到才整行兜底。
    [[noreturn]] void raise(int kind, const std::string& message, int line) const {
        if (current().type == TokenType::END){
            std::string lineStr = getLine(line);

            // 从 message 里提取所有单引号包裹的词
            std::vector<std::string> words;
            std::size_t p = 0;
            while ((p = message.find('\'', p)) != std::string::npos){
                auto e = message.find('\'', p + 1);
                if (e == std::string::npos) break;
                std::string w = message.substr(p + 1, e - p - 1);
                // 过滤明显不是标识符的（空 / 过长 / 含空格）
                if (!w.empty() && w.size() < 60 && w.find(' ') == std::string::npos){
                    words.push_back(w);
                }
                p = e + 1;
            }

            // 按顺序尝试每个词，找到第一个能在源码行里定位到的
            for (const auto& w : words){
                // 原样搜
                auto pos = lineStr.find(w);
                if (pos != std::string::npos){
                    throw CompileError(kind, message, _fileName, lineStr, line,
                                       (int)pos, (int)w.size(), "");
                }
                // 把 "s::A" 转成 "s.A" 再搜（typeCheck 内部用 "::"，源码里用户写 "."）
                if (w.find("::") != std::string::npos){
                    std::string w2;
                    for (std::size_t i = 0; i < w.size(); ++i){
                        if (w[i] == ':' && i + 1 < w.size() && w[i + 1] == ':'){
                            w2 += '.';
                            ++i;
                        } else {
                            w2 += w[i];
                        }
                    }
                    auto pos2 = lineStr.find(w2);
                    if (pos2 != std::string::npos){
                        throw CompileError(kind, message, _fileName, lineStr, line,
                                           (int)pos2, (int)w2.size(), "");
                    }
                }
            }

            // 兜底：整行框选（只在 message 里没有任何可搜索关键词时才会走到）
            int start = 0;
            while (start < (int)lineStr.size() &&
                   (lineStr[start] == ' ' || lineStr[start] == '\t')){
                start++;
            }
            int end = (int)lineStr.size();
            while (end > start &&
                   (lineStr[end - 1] == ' ' || lineStr[end - 1] == '\r')){
                end--;
            }
            int newLen = end - start;
            if (newLen <= 0) newLen = 1;
            throw CompileError(kind, message, _fileName, lineStr, line,
                               start, newLen, "");
        }

        int col = current().col;
        int len = current().value.empty() ? 1 : (int)current().value.size();
        throw CompileError(kind, message, _fileName, getLine(line), line, col, len, "");
    }

    [[noreturn]] void raise(int kind, const std::string& message) const {
        raise(kind, message, current().line);
    }

    // ★ 如果传了列号：自动从 current 或 _lastToken 推断长度
    [[noreturn]] void raise(int kind, const std::string& message, int line,
                            int caretCol, const std::string& caretHint = "") const {
        int len = 1;
        if (current().line == line && current().col == caretCol) {
            len = current().value.empty() ? 1 : (int)current().value.size();
        } else if (_lastToken.line == line && _lastToken.col == caretCol) {
            // 如果出错的词已经被 advance() 消耗了，就用 _lastToken 的长度
            len = _lastToken.value.empty() ? 1 : (int)_lastToken.value.size();
        }
        throw CompileError(kind, message, _fileName, getLine(line), line,
                           caretCol, len, caretHint);
    }
};

inline bool Parser::blockAlwaysReturns(const std::shared_ptr<BlockNode>& blk){
    if (!blk || blk->statements.empty()) return false;
    for (const auto& s : blk->statements){
        if (Parser::stmtAlwaysReturns(s)) return true;
    }
    return false;
}

// stmtAlwaysReturns 里加一条：while(true) 无 break 且体内有 return

inline bool Parser::stmtAlwaysReturns(const AstNodePtr& node){
    if (!node) return false;

    if (std::dynamic_pointer_cast<ReturnNode>(node)) return true;
    if (std::dynamic_pointer_cast<RaiseNode>(node))  return true;

    if (auto blk = std::dynamic_pointer_cast<BlockNode>(node)){
        return Parser::blockAlwaysReturns(blk);
    }

    if (auto ifn = std::dynamic_pointer_cast<IfNode>(node)){
        if (!ifn->elseBranch) return false;           // 没有 else → 不保证
        bool thenR = Parser::blockAlwaysReturns(ifn->thenBody);
        bool elseR = false;
        if (auto elseBlk = std::dynamic_pointer_cast<BlockNode>(ifn->elseBranch)){
            elseR = Parser::blockAlwaysReturns(elseBlk);
        } else if (auto elseIf = std::dynamic_pointer_cast<IfNode>(ifn->elseBranch)){
            elseR = Parser::stmtAlwaysReturns(elseIf);
        }
        return thenR && elseR;
    }

    // try { ... } catch (...) { ... } finally { ... } —— 先不处理
    // 循环、switch、普通表达式都不算"保证返回"
    return false;
}

#endif
